#include "analysis/recurrences.h"
#include "analysis/andersen.h"
#include "ir/callee.h"
#include <llvm/ADT/DenseMap.h>
#include <llvm/ADT/SetVector.h>
#include <llvm/ADT/SmallPtrSet.h>
#include <llvm/Analysis/AssumptionCache.h>
#include <llvm/Analysis/LoopInfo.h>
#include <llvm/Analysis/ScalarEvolution.h>
#include <llvm/Analysis/ScalarEvolutionExpressions.h>
#include <llvm/Analysis/TargetLibraryInfo.h>
#include <llvm/Analysis/ValueTracking.h>
#include <llvm/IR/Dominators.h>
#include <llvm/IR/InstIterator.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/PatternMatch.h>
#include <map>
#include <optional>

using namespace llvm;

namespace vereda::analysis {

// Count executions of an instruction in the nested loops of one iteration.
// A store before the exiting test executes once more than the backedge count.
static std::optional<APInt> executions(Instruction &i, Loop *outer, LoopInfo &li, DominatorTree &dt,
                                       ScalarEvolution &se, unsigned width,
                                       Value *&trip) {
  APInt count(width, 1);
  BasicBlock *executed = i.getParent();
  for (Loop *l = li.getLoopFor(i.getParent()); l != outer; l = l->getParentLoop()) {
    if (!l)
      return std::nullopt;
    BasicBlock *exit = l->getExitingBlock();
    BasicBlock *latch = l->getLoopLatch();
    if (!exit || !latch || !dt.dominates(i.getParent(), latch))
      return std::nullopt;
    auto *backedges = dyn_cast<SCEVConstant>(se.getBackedgeTakenCount(l));
    if (!backedges) {
      // For a single symbolic factor, keep the SSA name to match against
      // a caller accumulator. The candidate is checked even on skipped calls.
      auto *n = dyn_cast<SCEVUnknown>(se.getBackedgeTakenCount(l));
      if (n && l->getParentLoop() == outer && count.isOne() &&
          !dt.dominates(i.getParent(), exit))
        trip = n->getValue();
      return std::nullopt;
    }
    APInt n = backedges->getAPInt().zextOrTrunc(width);
    if (dt.dominates(i.getParent(), exit))
      ++n;
    count *= n;
    executed = l->getHeader();
  }
  if (outer) {
    BasicBlock *latch = outer->getLoopLatch();
    if (!latch || !dt.dominates(i.getParent(), latch))
      return std::nullopt;
  } else {
    for (BasicBlock &block : *i.getFunction())
      if (isa<ReturnInst>(block.getTerminator()) && !dt.dominates(executed, &block))
        return std::nullopt;
  }
  return count;
}

struct GlobalStep {
  GlobalVariable *global;
  APInt step;
  bool valid = true;
  unsigned discard = 0; // High bits above the updated slice.
  bool variable = false;

  Value *trip = nullptr;
  SmallVector<GlobalVariable *, 2> others{};

  void repeat(Instruction &i, Loop *scope, LoopInfo &li, DominatorTree &dt,
              ScalarEvolution &se) {
    Value *factor = nullptr;
    auto count = executions(i, scope, li, dt, se, step.getBitWidth(), factor);
    if (count) {
      step *= *count;
    } else {
      trip = variable ? nullptr : factor;
      variable = true;
    }
  }
};

// Bind pointer formals at each call site, including forwarded arguments.
using Address = std::pair<GlobalVariable *, uint64_t>;
using Bindings = std::map<Argument *, Address>;

static Address address(Value *p, const DataLayout &dl, const Bindings &bindings) {
  int64_t offset;
  Value *base = GetPointerBaseWithConstantOffset(p, offset, dl)->stripPointerCastsAndAliases();
  if (auto *arg = dyn_cast<Argument>(base)) {
    auto it = bindings.find(arg);
    auto [global, start] = it == bindings.end() ? Address{} : it->second;
    return {global, start + uint64_t(offset)};
  }
  return {dyn_cast<GlobalVariable>(base), uint64_t(offset)};
}

// An update through a changing alias advances the sum of its targets.
// Andersen hints only select operands. Entry and preservation still check
// the equation against the actual memory, including any unlisted targets.
static SmallVector<GlobalVariable *, 2> targets(Andersen &graph, Value *pointer,
                                                Type *type) {
  SmallVector<GlobalVariable *, 2> result;
  for (auto [object, offset] : graph.hints(pointer)) {
    auto *g = dyn_cast_or_null<GlobalVariable>(object);
    if (!g || offset || g->getValueType() != type)
      return {};
    result.push_back(const_cast<GlobalVariable *>(g));
  }
  return result;
}

// One immutable IR and points-to graph per recurrenceCandidates invocation.
// The map keeps references stable while a nested call adds another function.
struct FunctionAnalysis {
  DominatorTree dt;
  LoopInfo li;
  AssumptionCache ac;
  TargetLibraryInfoImpl tlii;
  TargetLibraryInfo tli;
  ScalarEvolution se;
  std::map<Bindings, std::vector<GlobalStep>> summaries;
  DenseMap<BasicBlock *, unsigned> order;

  explicit FunctionAnalysis(Function &f)
      : dt(f), li(dt), ac(f), tlii(f.getParent()->getTargetTriple()), tli(tlii),
        se(f, tli, ac, dt, li) {}
};

struct Analyses {
  std::map<Function *, FunctionAnalysis> functions;
  SmallPtrSet<Function *, 8> active;
  unsigned cycles = 0;
  DenseMap<Function *, DenseMap<GlobalVariable *, Value *>> initializers;

  FunctionAnalysis &get(Function &f) { return functions.try_emplace(&f, f).first->second; }
};

// Follow direct calls, rejecting recursion and unrecognized writes.
// These are proposals only; the step checks their actual memory effects.
static std::vector<GlobalStep> globalSteps(Function &f, Loop *outer, Andersen &graph,
                                           Analyses &cache,
                                           const Bindings &bindings = Bindings{}) {
  if (!cache.active.insert(&f).second) {
    ++cache.cycles;
    std::vector<GlobalStep> invalid;
    for (GlobalVariable &g : f.getParent()->globals())
      if (g.getValueType()->isIntegerTy())
        invalid.push_back({&g, APInt(g.getValueType()->getIntegerBitWidth(), 0), false});
    return invalid;
  }
  auto &info = cache.get(f);
  auto &dt = info.dt;
  auto &li = info.li;
  auto &se = info.se;
  unsigned cycles = cache.cycles;
  if (!outer)
    if (auto it = info.summaries.find(bindings); it != info.summaries.end()) {
      cache.active.erase(&f);
      return it->second;
    }
  Loop *scope = outer;
  const DataLayout &dl = f.getDataLayout();
  DenseMap<GlobalVariable *, unsigned> stores;
  std::vector<GlobalStep> out;
  // Keep function order for composed proposals. Only blocks in scope
  // can contribute an effect to an outer loop.
  SmallVector<BasicBlock *, 16> blocks;
  if (scope) {
    blocks.append(scope->block_begin(), scope->block_end());
    if (info.order.empty())
      for (BasicBlock &bb : f)
        info.order.try_emplace(&bb, info.order.size());
    llvm::sort(blocks, [&](auto *a, auto *b) {
      return info.order.lookup(a) < info.order.lookup(b);
    });
  } else {
    for (BasicBlock &bb : f)
      blocks.push_back(&bb);
  }
  for (auto *bb : blocks) {
    for (Instruction &i : *bb) {
      if (auto *store = dyn_cast<StoreInst>(&i)) {
        auto [g, offset] = address(store->getPointerOperand(), dl, bindings);
        SmallVector<GlobalVariable *, 2> alternatives;
        if (!g && isa<BinaryOperator>(store->getValueOperand()) &&
            store->getValueOperand()->getType()->isIntegerTy()) {
          alternatives = targets(graph, store->getPointerOperand(), store->getValueOperand()->getType());
          if (!alternatives.empty()) {
            g = alternatives.pop_back_val();
            offset = 0;
          }
        }
        if (!g || !g->getValueType()->isIntegerTy())
          continue;
        ++stores[g];
        if (!store->getValueOperand()->getType()->isIntegerTy())
          continue;
        auto *bin = dyn_cast<BinaryOperator>(store->getValueOperand());
        if (!bin ||
            (bin->getOpcode() != Instruction::Add && bin->getOpcode() != Instruction::Sub) ||
            store->isVolatile() || store->isAtomic())
          continue;
        auto *load = dyn_cast<LoadInst>(bin->getOperand(0));
        auto *constant = dyn_cast<ConstantInt>(bin->getOperand(1));
        if ((!load || !constant) && bin->getOpcode() == Instruction::Add) {
          load = dyn_cast<LoadInst>(bin->getOperand(1));
          constant = dyn_cast<ConstantInt>(bin->getOperand(0));
        }
        if (!load || !constant || load->isVolatile() || load->isAtomic() ||
            (load->getPointerOperand() != store->getPointerOperand() &&
             address(load->getPointerOperand(), dl, bindings) != Address(g, offset)))
          continue;
        unsigned w = g->getValueType()->getIntegerBitWidth();
        unsigned bits = constant->getBitWidth();
        if (bits > w || offset > (w - bits) / 8 ||
            (bits != w && (bits % 8 || w % 8)))
          continue;
        // Adding d to bits [lo, lo+bits) adds d*2^lo to the cell modulo
        // 2^(lo+bits). A carry out of the slice never reaches higher bytes.
        unsigned lo = dl.isLittleEndian() ? offset * 8 : w - bits - offset * 8;
        APInt delta = bin->getOpcode() == Instruction::Sub ? -constant->getValue()
                                                           : constant->getValue();
        GlobalStep effect{g, delta.zextOrTrunc(w) << lo};
        effect.discard = w - bits - lo;
        effect.others = std::move(alternatives);
        effect.repeat(i, scope, li, dt, se);
        out.push_back(std::move(effect));
      } else if (auto *call = dyn_cast<CallBase>(&i)) {
        Function *callee = ir::calledFunction(*call);
        if (!callee || callee->isDeclaration())
          continue;
        Bindings actuals;
        for (Argument &arg : callee->args()) {
          if (!arg.getType()->isPointerTy() || arg.getArgNo() >= call->arg_size())
            continue;
          Value *actual = call->getArgOperand(arg.getArgNo());
          if (actual->getType()->isPointerTy())
            actuals[&arg] = address(actual, dl, bindings);
        }
        for (auto effect : globalSteps(*callee, nullptr, graph, cache, actuals)) {
          stores[effect.global] += effect.valid ? 1 : 2;
          if (auto *arg = dyn_cast_or_null<Argument>(effect.trip);
              arg && arg->getParent() == callee)
            effect.trip = ir::calledArgument(*call, *arg);
          effect.repeat(i, scope, li, dt, se);
          out.push_back(std::move(effect));
        }
      }
    }
  }
  cache.active.erase(&f);
  // Compose additive effects before returning to the caller. Fixed
  // dominating stores sum directly; conditional/variable stores combine by
  // GCD of their strides so branch updates still yield a valid congruence.
  DenseMap<GlobalVariable *, unsigned> first;
  for (unsigned i = 0; i < out.size(); ++i) {
    auto &s = out[i];
    auto [it, fresh] = first.try_emplace(s.global, i);
    if (fresh)
      continue;
    auto &base = out[it->second];
    if (base.others != s.others)
      continue;
    if (!base.variable && !s.variable) {
      base.step += s.step;
      base.discard = std::max(base.discard, s.discard);
      --stores[s.global];
      s.valid = false;
    } else {
      if (base.step.isZero())
        base.step = s.step;
      else if (!s.step.isZero())
        base.step = APIntOps::GreatestCommonDivisor(base.step.abs(), s.step.abs());
      base.discard = std::max(base.discard, s.discard);
      base.variable = true;
      base.trip = nullptr;
      --stores[s.global];
      s.valid = false;
    }
  }
  llvm::erase_if(out, [&](const GlobalStep &s) { return !s.valid || stores[s.global] != 1; });
  for (const auto &entry : stores) {
    GlobalVariable *g = entry.first;
    bool found = llvm::any_of(out, [&](const GlobalStep &s) { return s.global == g; });
    if (!found)
      out.push_back({g, APInt(g->getValueType()->getIntegerBitWidth(), 0), false});
  }
  // A recursive descent can depend on the caller stack. Only reuse
  // whole-function summaries that did not encounter a back edge.
  if (!outer && cycles == cache.cycles)
    info.summaries.emplace(bindings, out);
  return out;
}

// Multiplying by 2^(w-k) discards all but the low k bits. Thus this
// equality is exactly (value - start) modulo 2^k = 0, including wraparound.
static void congruence(std::vector<Candidate> &out, BasicBlock *header, Value *value,
                       const SCEV *start, unsigned w, unsigned k) {
  if (!k)
    return;
  APInt coefficient = APInt::getOneBitSet(w, w - k);
  Candidate c{header, {{value, coefficient}}, {}};
  APInt right(w, 0);
  if (auto *known = dyn_cast<SCEVConstant>(start))
    right = coefficient * known->getAPInt();
  else
    c.terms.push_back({cast<SCEVUnknown>(start)->getValue(), -coefficient});
  c.allowed.push_back(ConstantRange(right));
  out.push_back(std::move(c));
}

// Compute distinct offsets relative to one header phi, bottom up. Neither
// multiplicity nor path order matters for a common step or a remainder.
// Constant merges have a separate cache since they cannot use the header.
// An empty entry during descent rejects cycles and stays empty on failure.
class Offsets {
  using Choices = SmallSetVector<APInt, 4>;
  using Memo = std::map<Value *, std::optional<Choices>>;
  PHINode &phi;
  Loop &loop;
  bool single;
  Memo constants, offsets;

  const Choices *collect(Value *v, bool constant) {
    auto [it, fresh] = (constant ? constants : offsets).try_emplace(v);
    auto &result = it->second;
    if (!fresh)
      return result ? &*result : nullptr;
    Choices out;
    auto merge = [&](Value *operand) {
      auto *part = collect(operand, constant);
      if (!part)
        return false;
      out.insert(part->begin(), part->end());
      return true;
    };
    if (!constant && v == &phi)
      out.insert(APInt(phi.getType()->getIntegerBitWidth(), 0));
    else if (constant && isa<ConstantInt>(v))
      out.insert(cast<ConstantInt>(v)->getValue());
    else if (!constant && (!isa<Instruction>(v) || !loop.contains(cast<Instruction>(v))))
      return nullptr;
    else if (auto *p = dyn_cast<PHINode>(v)) {
      for (Value *incoming : p->incoming_values())
        if (!merge(incoming))
          return nullptr;
    } else if (auto *select = dyn_cast<SelectInst>(v)) {
      if (!merge(select->getTrueValue()) || !merge(select->getFalseValue()))
        return nullptr;
    } else if (auto *op = dyn_cast<BinaryOperator>(v);
               !constant && op && (op->getOpcode() == Instruction::Add ||
                                   op->getOpcode() == Instruction::Sub)) {
      auto *steps = collect(op->getOperand(1), true);
      Value *base = op->getOperand(0);
      if (!steps && op->getOpcode() == Instruction::Add) {
        steps = collect(base, true);
        base = op->getOperand(1);
      }
      if (!steps)
        return nullptr;
      auto *prior = collect(base, false);
      if (!prior)
        return nullptr;
      for (const APInt &step : *steps)
        for (const APInt &offset : *prior)
          out.insert(op->getOpcode() == Instruction::Add ? offset + step : offset - step);
    } else
      return nullptr;
    // Union and modular translation cannot collapse two distinct
    // choices to one. A constant-step query can fail immediately.
    if (single && out.size() > 1)
      return nullptr;
    return &result.emplace(std::move(out));
  }

public:
  Offsets(PHINode &phi, Loop &loop, bool single)
      : phi(phi), loop(loop), single(single) {}
  const Choices *get(Value *v) { return collect(v, false); }
};

struct ExitCounter {
  PHINode *phi;
  APInt start;
  APInt step;
  bool signedGuard;
  Value *strictUnsignedLimit;
};

// Find an affine counter in the header's exit test. Its bounds,
// and every relation proposed from it below, still need induction checks.
static std::optional<ExitCounter> exitCounter(Loop &loop, ScalarEvolution &se) {
  auto *branch = dyn_cast<CondBrInst>(loop.getHeader()->getTerminator());
  if (!branch || loop.contains(branch->getSuccessor(0)) ==
                     loop.contains(branch->getSuccessor(1)))
    return std::nullopt;
  auto *cmp = dyn_cast<ICmpInst>(branch->getCondition());
  if (!cmp)
    return std::nullopt;
  auto predicate = cmp->getPredicate();
  auto *phi = dyn_cast<PHINode>(cmp->getOperand(0));
  Value *limit = cmp->getOperand(1);
  if (!phi) {
    phi = dyn_cast<PHINode>(limit);
    limit = cmp->getOperand(0);
    predicate = ICmpInst::getSwappedPredicate(predicate);
  }
  if (!loop.contains(branch->getSuccessor(0)))
    predicate = ICmpInst::getInversePredicate(predicate);
  bool unsignedGuard = predicate == ICmpInst::ICMP_ULT || predicate == ICmpInst::ICMP_ULE;
  bool signedGuard = predicate == ICmpInst::ICMP_SLT || predicate == ICmpInst::ICMP_SLE;
  if (!phi || phi->getParent() != loop.getHeader() || !phi->getType()->isIntegerTy() ||
      !loop.isLoopInvariant(limit) || !(unsignedGuard || (signedGuard && !loop.getSubLoops().empty())))
    return std::nullopt;
  auto *rec = dyn_cast<SCEVAddRecExpr>(se.getSCEV(phi));
  if (!rec || rec->getLoop() != &loop || !rec->isAffine())
    return std::nullopt;
  auto *start = dyn_cast<SCEVConstant>(rec->getStart());
  auto *step = dyn_cast<SCEVConstant>(rec->getStepRecurrence(se));
  if (!start || !step || start->getAPInt().isNegative() ||
      !step->getAPInt().isStrictlyPositive())
    return std::nullopt;
  return ExitCounter{phi, start->getAPInt(), step->getAPInt(), signedGuard,
                     predicate == ICmpInst::ICMP_ULT ? limit : nullptr};
}

std::optional<APInt> constantStep(PHINode &phi, Loop &loop) {
  Offsets offsets(phi, loop, /*single=*/true);
  std::optional<APInt> step;
  for (unsigned n = 0; n < phi.getNumIncomingValues(); ++n) {
    if (!loop.contains(phi.getIncomingBlock(n)))
      continue;
    auto *deltas = offsets.get(phi.getIncomingValue(n));
    if (!deltas)
      return std::nullopt;
    for (const APInt &delta : *deltas) {
      if (step && *step != delta)
        return std::nullopt;
      step = delta;
    }
  }
  return step;
}

static bool proposeRemainders(std::vector<Candidate> &out, Loop &loop, Value *value,
                              Value *start, ArrayRef<APInt> deltas) {
  unsigned w = deltas.front().getBitWidth();
  APInt gcd(w, 0);
  for (const APInt &delta : deltas)
    gcd = APIntOps::GreatestCommonDivisor(gcd, delta.isNegative() ? -delta
                                                                  : delta);
  SmallVector<APInt, 4> moduli;
  auto addModulus = [&](const APInt &m) {
    if (m.ugt(1) &&
        llvm::all_of(deltas,
                     [&](const APInt &d) {
                       return (d.isNegative() ? -d : d).urem(m).isZero();
                     }) &&
        !llvm::is_contained(moduli, m))
      moduli.push_back(m);
  };
  addModulus(gcd);
  for (BasicBlock *block : loop.blocks())
    for (Instruction &i : *block)
      if (i.getOpcode() == Instruction::URem ||
          i.getOpcode() == Instruction::SRem)
        if (auto *m = dyn_cast<ConstantInt>(i.getOperand(1));
            m && m->getValue().getActiveBits() <= w)
          addModulus(m->getValue().zextOrTrunc(w));
  for (const APInt &m : moduli) {
    Candidate c{loop.getHeader(), {{value, APInt(w, 1)}}, {}};
    APInt remainder(w, 0);
    if (auto *constant = dyn_cast<ConstantInt>(start))
      remainder = constant->getValue().urem(m);
    else
      c.terms.push_back({start, APInt::getAllOnes(w)});
    c.modulus = m;
    c.allowed.push_back(ConstantRange(remainder));
    out.push_back(std::move(c));
  }
  return !moduli.empty();
}

// For an update such as sum + (i & mask), offsets() has no merge of
// constants to enumerate. The unsigned maximum suggests a scale for a
// checked bound. Zero denotes no useful positive increment.
static APInt incrementBound(Value *next, PHINode &phi, ScalarEvolution &se) {
  using namespace PatternMatch;
  Value *delta;
  if (match(next, m_c_Add(m_Specific(&phi), m_Value(delta))) && !isa<Constant>(delta))
    return se.getUnsignedRangeMax(se.getSCEV(delta));
  return APInt(phi.getType()->getIntegerBitWidth(), 0);
}

// Remainders are checked claims, including for unsigned updates that can wrap.
// Signed source values use the same integer IR types. Their unsigned view can
// lose a congruence at zero or on wrapping; the preservation check must reject
// it.
static void remainderCandidates(std::vector<Candidate> &out, Loop &loop, ScalarEvolution &se) {
  auto counter = exitCounter(loop, se);
  bool proposedLimit = false;
  bool unitLoop = counter && counter->strictUnsignedLimit && counter->step.isOne() &&
                  counter->start.isZero();
  for (PHINode &phi : loop.getHeader()->phis()) {
    if (!phi.getType()->isIntegerTy())
      continue;
    unsigned w = phi.getType()->getIntegerBitWidth();
    Value *start = nullptr;
    Offsets offsets(phi, loop, /*single=*/false);
    SmallVector<APInt, 4> deltas;
    bool valid = true;
    for (unsigned n = 0; n < phi.getNumIncomingValues(); ++n) {
      Value *v = phi.getIncomingValue(n);
      if (!loop.contains(phi.getIncomingBlock(n))) {
        if (start && start != v)
          valid = false;
        start = v;
      } else {
        if (auto *edge = offsets.get(v))
          deltas.append(edge->begin(), edge->end());
        else {
          if (!unitLoop || phi.getType() != counter->phi->getType() ||
              !incrementBound(v, phi, se).isOne()) {
            valid = false;
            break;
          }
          deltas.append({APInt(w, 0), APInt(w, 1)});
        }
      }
    }
    if (!valid || !start || deltas.empty())
      continue;
    bool hasModulus = proposeRemainders(out, loop, &phi, start, deltas);
    auto *initial = dyn_cast<ConstantInt>(start);
    bool conditionalCount = counter && counter->phi != &phi &&
        counter->phi->getType() == phi.getType() && counter->step.isOne() &&
        llvm::is_contained(deltas, APInt(w, 0)) && llvm::is_contained(deltas, APInt(w, 1)) &&
        llvm::all_of(deltas, [](const APInt &d) { return d.isZero() || d.isOne(); });
    if (conditionalCount && unitLoop && initial && initial->isZero()) {
      // The strict guard keeps the unit counter from wrapping. Propose
      // both links of s <= i <= limit for entry and preservation checks.
      out.push_back(unsignedLE(loop.getHeader(), &phi, counter->phi));
      if (!proposedLimit)
        out.push_back(unsignedLE(loop.getHeader(), counter->phi, counter->strictUnsignedLimit));
      proposedLimit = true;
    }
    if (conditionalCount && unitLoop && initial && initial->getValue().isStrictlyPositive()) {
      // Propose the two pieces of a thresholded unit counter. These are
      // hypotheses checked at entry and preservation, including the crossing;
      // a reversed/mismatched update must be rejected, never trusted.
      bool threshold = false;
      for (BasicBlock *bb : loop.blocks())
        for (Instruction &inst : *bb)
          if (auto *cmp = dyn_cast<ICmpInst>(&inst))
            for (unsigned side = 0; side < 2; ++side) {
              auto *bound = dyn_cast<ConstantInt>(cmp->getOperand(1 - side));
              if (cmp->getOperand(side) != counter->phi || !bound) continue;
              auto pred = side ? ICmpInst::getSwappedPredicate(cmp->getPredicate())
                               : cmp->getPredicate();
              bool strict = pred == ICmpInst::ICMP_UGT || pred == ICmpInst::ICMP_SGT ||
                            pred == ICmpInst::ICMP_ULE || pred == ICmpInst::ICMP_SLE;
              bool cut = strict || pred == ICmpInst::ICMP_UGE || pred == ICmpInst::ICMP_SGE ||
                         pred == ICmpInst::ICMP_ULT || pred == ICmpInst::ICMP_SLT;
              threshold |= cut && bound->getValue() ==
                  initial->getValue() - APInt(w, strict ? 1 : 0);
            }
      if (threshold && w > 1) {
        APInt one(w, 1);
        auto *before = ConstantInt::get(phi.getType(), initial->getValue() - one);
        Candidate low{loop.getHeader(), {{&phi, one}}, {ConstantRange(initial->getValue())}};
        low.ifSignedLE = std::pair<const Value *, const Value *>{counter->phi, before};
        out.push_back(std::move(low));
        Candidate high{loop.getHeader(), {{&phi, one}, {counter->phi, -one}},
                       {ConstantRange(APInt(w, 0))}};
        high.ifSignedLE = std::pair<const Value *, const Value *>{initial, counter->phi};
        out.push_back(std::move(high));
      }
    }
    if (conditionalCount && counter->signedGuard) {
      // The conditional counter advances at most once per outer iteration.
      // Both distances are modular: entry and preservation must rule out
      // wraparound before the inner loop may rely on the outer start.
      APInt one(w, 1);
      ConstantRange nonnegative(APInt(w, 0), APInt::getSignedMinValue(w));
      out.push_back({loop.getHeader(), {{&phi, one}, {start, -one}}, {nonnegative}});
      out.push_back({loop.getHeader(), {{counter->phi, one}, {&phi, -one}, {start, one}},
                     {nonnegative.add(counter->start)}});
    }
    if (hasModulus && counter && !counter->signedGuard && &phi != counter->phi && w > 1 &&
        counter->step.getBitWidth() == w && initial &&
        initial->getValue() == counter->start &&
        llvm::any_of(deltas, [](const APInt &d) { return d.isZero(); }) &&
        llvm::any_of(deltas, [](const APInt &d) { return !d.isZero(); }) &&
        llvm::all_of(deltas, [&](const APInt &d) {
          return !d.isNegative() && d.ule(counter->step);
        })) {
      // Conditional counters can otherwise admit high-bit modular aliases.
      // Propose both ranges together, but assume neither without checking it.
      ConstantRange nonnegative(APInt(w, 0), APInt::getSignedMinValue(w));
      APInt one(w, 1);
      out.push_back({loop.getHeader(), {{&phi, one}}, {nonnegative}});
      out.push_back({loop.getHeader(), {{counter->phi, one}, {&phi, -one}}, {nonnegative}});
    }
  }
}

// Recognize a unit counter tested either at the header or after its
// update. For a countdown, the incoming counter supplies the total budget.
static void countBounds(std::vector<Candidate> &out, Loop &loop, ScalarEvolution &se) {
  using namespace PatternMatch;
  BasicBlock *header = loop.getHeader(), *entry = loop.getLoopPreheader();
  BasicBlock *exit = loop.getExitingBlock(), *latch = loop.getLoopLatch();
  if (!entry || !latch || !exit || (exit != header && exit != latch))
    return;
  auto *branch = dyn_cast<CondBrInst>(exit->getTerminator());
  auto *cmp = branch ? dyn_cast<ICmpInst>(branch->getCondition()) : nullptr;
  if (!cmp)
    return;
  auto pred = loop.contains(branch->getSuccessor(0)) ? cmp->getPredicate()
                                                     : cmp->getInversePredicate();
  Value *tested = cmp->getOperand(0), *limit = cmp->getOperand(1);
  if (loop.isLoopInvariant(tested)) {
    std::swap(tested, limit);
    pred = ICmpInst::getSwappedPredicate(pred);
  }
  if (!loop.isLoopInvariant(limit) || !tested->getType()->isIntegerTy() ||
      !isa<Argument, Instruction, ConstantInt>(limit))
    return;
  PHINode *index = nullptr;
  for (PHINode &p : header->phis())
    if (&p == tested || (exit == latch && p.getIncomingValueForBlock(latch) == tested)) {
      index = &p;
      break;
    }
  if (!index || index->getType()->isIntegerTy(1))
    return;
  auto step = constantStep(*index, loop);
  if (!step || (!step->isOne() && !step->isAllOnes()))
    return;
  bool down = step->isAllOnes(), post = index != tested;
  Value *start = index->getIncomingValueForBlock(entry);
  if (down) {
    if (post || !match(limit, m_Zero()) || !isa<Argument, Instruction, ConstantInt>(start) ||
        (pred != ICmpInst::ICMP_NE && pred != ICmpInst::ICMP_SGT &&
         pred != ICmpInst::ICMP_UGT))
      return;
  } else if (pred != ICmpInst::ICMP_NE && pred != ICmpInst::ICMP_SLT &&
             pred != ICmpInst::ICMP_ULT)
    return;

  bool proposedLimit = false;
  for (PHINode &sum : header->phis()) {
    if (&sum == index || sum.getType() != index->getType() ||
        !match(sum.getIncomingValueForBlock(entry), m_Zero()))
      continue;
    APInt scale = incrementBound(sum.getIncomingValueForBlock(latch), sum, se);
    if (scale.isZero() || scale.isAllOnes())
      continue;
    // remainderCandidates already covers a bit count under i <u n from zero.
    if (!down && !post && pred == ICmpInst::ICMP_ULT && scale.isOne() && match(start, m_Zero()))
      continue;
    if (!down && !proposedLimit) {
      auto c = unsignedLE(header, index, limit);
      // A bottom test compares the updated counter. The strict bound
      // must also hold before the first iteration, even if n can be zero.
      if (post) {
        unsigned w = c.allowed.front().getBitWidth();
        c.allowed.front() = ConstantRange(APInt(w, 1), APInt::getSignedMinValue(w));
      }
      out.push_back(std::move(c));
      proposedLimit = true;
    }
    // For an increasing index, s <= i suffices even when i starts at
    // an outer counter. Dropping the start avoids a third symbolic term.
    if (!down && scale.isOne()) {
      out.push_back(unsignedLE(header, &sum, index));
      continue;
    }
    // Propose sum <= scale * i or sum <= scale * (start - i).
    // Even when start < i, scale * i + sum fits in bits + activeBits
    // unsigned bits. Reserve a sign bit and use a standard witness width
    // when possible. This leaves the actual program products unchanged.
    unsigned w = std::max(64u, scale.getBitWidth() + scale.getActiveBits() + 1);
    APInt factor = scale.zext(w);
    Candidate c{header, {{down ? start : index, factor}, {&sum, APInt::getAllOnes(w)}},
                {ConstantRange(APInt(w, 0), APInt::getSignedMinValue(w))}};
    if (down)
      c.terms.emplace_back(index, -factor);
    c.zeroExtendTerms = true;
    out.push_back(std::move(c));
  }
}

static void recurrenceBounds(std::vector<Candidate> &out, Loop &loop,
                              ScalarEvolution &se, bool guardEntry);

// A caller can observe a residue restored by a whole callee loop even
// when the intermediate stores do not preserve it. Propose the observed
// projection at the caller header. The initializer supplies a conjecture
// only. Both entry and preservation must check the actual memory cell.
static void globalResidues(Loop &loop, std::vector<Candidate> &out) {
  for (BasicBlock *block : loop.blocks())
    for (Instruction &i : *block) {
      if (i.getOpcode() != Instruction::And && i.getOpcode() != Instruction::URem)
        continue;
      auto *load = dyn_cast<LoadInst>(i.getOperand(0));
      auto *constant = dyn_cast<ConstantInt>(i.getOperand(1));
      if (!load || !load->isSimple() || !constant)
        continue;
      auto *g = dyn_cast<GlobalVariable>(load->getPointerOperand());
      if (!g || !g->hasInitializer() || g->getValueType() != load->getType())
        continue;
      auto *start = dyn_cast<ConstantInt>(g->getInitializer());
      APInt modulus = constant->getValue();
      if (i.getOpcode() == Instruction::And && !(++modulus).isPowerOf2())
        continue;
      if (!start || modulus.ule(1))
        continue;
      out.push_back({loop.getHeader(), {{g, APInt(modulus.getBitWidth(), 1)}},
                     {ConstantRange(start->getValue().urem(modulus))}, modulus});
    }
}

// Match the change of a sum of cells to a counter. A symbolic trip
// factor cancels when the same SSA value increments the caller counter.
static void correlatedSteps(std::vector<Candidate> &out, Loop &loop,
                            ScalarEvolution &se, const GlobalStep &effect,
                            const SCEV *start) {
  if (effect.discard || (effect.variable && !effect.trip) ||
      (!effect.variable && effect.others.empty()))
    return;
  BasicBlock *latch = loop.getLoopLatch();
  BasicBlock *before = loop.getLoopPreheader();
  if (!latch || !before)
    return;
  unsigned w = effect.step.getBitWidth();
  for (PHINode &phi : loop.getHeader()->phis()) {
    if (!phi.getType()->isIntegerTy(w))
      continue;
    APInt scale(w, 1);
    if (effect.trip) {
      using namespace PatternMatch;
      if (!match(phi.getIncomingValueForBlock(latch),
                 m_c_Add(m_Specific(&phi), m_Specific(effect.trip))))
        continue;
    } else {
      auto step = constantStep(phi, loop);
      if (!step)
        continue;
      scale = *step;
    }
    Value *initial = isa<SCEVConstant>(start) ? cast<SCEVConstant>(start)->getValue()
                                              : cast<SCEVUnknown>(start)->getValue();
    Candidate c{loop.getHeader(),
                {{effect.global, scale}, {initial, -scale}, {&phi, -effect.step},
                 {phi.getIncomingValueForBlock(before), effect.step}},
                {ConstantRange(APInt(w, 0))}};
    for (GlobalVariable *g : effect.others) {
      if (!g->hasInitializer() || !isa<ConstantInt>(g->getInitializer()))
        return;
      c.terms.push_back({g, scale});
      c.terms.push_back({g->getInitializer(), -scale});
    }
    out.push_back(std::move(c));
  }
}

// Resolve an initializer's store in the calling frame. Other stores or
// paths that bypass the assignment are handled by the entry check.
static Value *storedByCall(CallBase &call, GlobalVariable *global, Analyses &cache) {
  Function *callee = ir::calledFunction(call);
  if (!callee || callee->isDeclaration())
    return nullptr;
  auto [it, fresh] = cache.initializers.try_emplace(callee);
  if (fresh)
    for (Instruction &i : instructions(*callee)) {
      auto *store = dyn_cast<StoreInst>(&i);
      if (!store)
        continue;
      auto *g = dyn_cast<GlobalVariable>(store->getPointerOperand()->stripPointerCasts());
      auto *value = store->getValueOperand();
      if (g && value->getType() == g->getValueType() && isa<Argument, ConstantInt>(value))
        it->second.try_emplace(g, value);
    }
  Value *value = it->second.lookup(global);
  if (auto *arg = dyn_cast_or_null<Argument>(value))
    return ir::calledArgument(call, *arg);
  return value;
}

std::vector<Candidate> recurrenceCandidates(Function &f, bool additional,
                                             Andersen *graph) {
  if (f.isDeclaration())
    return {};
  Analyses cache;
  auto &info = cache.get(f);
  auto &dt = info.dt;
  auto &li = info.li;
  auto &se = info.se;
  std::vector<Candidate> out;
  DenseMap<GlobalVariable *, SmallVector<Instruction *, 4>> accesses;
  SmallVector<CallBase *, 8> calls;
  if (additional && !li.empty())
    for (Instruction &i : instructions(f)) {
      Value *ptr = nullptr;
      if (auto *load = dyn_cast<LoadInst>(&i))
        ptr = load->getPointerOperand();
      else if (auto *store = dyn_cast<StoreInst>(&i))
        ptr = store->getPointerOperand();
      else if (auto *call = dyn_cast<CallBase>(&i))
        calls.push_back(call);
      if (ptr)
        if (auto *g = dyn_cast<GlobalVariable>(ptr->stripPointerCasts()))
          accesses[g].push_back(&i);
    }
  Andersen local(f);
  for (Loop *l : li.getLoopsInPreorder()) {
    if (additional) {
      remainderCandidates(out, *l, se);
      countBounds(out, *l, se);
    } else
      globalResidues(*l, out);
    struct Recurrence {
      Value *value;
      const SCEV *start;
      APInt step;
      unsigned discard;
    };
    DenseMap<unsigned, Recurrence> first; // by width
    std::vector<Candidate> distances;
    auto propose = [&](Value *value, const SCEV *start, const APInt &stride,
                       unsigned discard = 0, bool variable = false) {
      unsigned w = stride.getBitWidth();
      // An unknown number of updates still preserves divisibility by
      // gcd(stride, 2^w). It does not give a fixed slope against the phi.
      if (isa<GlobalVariable>(value) && !stride.isZero())
        congruence(out, l->getHeader(), value, start, w, stride.countr_zero());
      if (variable)
        return;
      if (additional && stride.isNegative() && !isa<GlobalVariable>(value)) {
        Value *initial = isa<SCEVConstant>(start)
                             ? cast<SCEVConstant>(start)->getValue()
                             : cast<SCEVUnknown>(start)->getValue();
        // The distance from a decreasing accumulator's start is nonnegative.
        // This is a checked modular range; wrapping can refute the proposal.
        APInt one(w, 1);
        distances.push_back({l->getHeader(), {{initial, one}, {value, -one}},
                              {ConstantRange(APInt(w, 0), APInt::getSignedMinValue(w))}});
      }
      auto [base, fresh] = first.try_emplace(w, Recurrence{value, start, stride, discard});
      if (fresh || base->second.value == value || (additional && !isa<GlobalVariable>(value)))
        return;
      Candidate c{l->getHeader(), {}, {}};
      APInt right = APInt::getZero(w);
      auto add = [&](Value *v, const SCEV *startOf, const APInt &k) {
        c.terms.push_back({v, k});
        if (auto *known = dyn_cast<SCEVConstant>(startOf))
          right += k * known->getAPInt();
        else
          c.terms.push_back({cast<SCEVUnknown>(startOf)->getValue(), -k});
      };
      // Project the equality to the low w-discard bits by scaling both
      // sides. Either recurrence can be the first one of this width.
      unsigned shift = std::max(discard, base->second.discard);
      add(base->second.value, base->second.start, stride << shift);
      add(value, start, (-base->second.step) << shift);
      c.allowed.push_back(ConstantRange(right));
      out.push_back(std::move(c));
    };
    for (PHINode &phi : l->getHeader()->phis()) {
      if (!phi.getType()->isIntegerTy())
        continue;
      auto *rec = dyn_cast<SCEVAddRecExpr>(se.getSCEV(&phi));
      if (!rec || rec->getLoop() != l || !rec->isAffine())
        continue;
      auto *step = dyn_cast<SCEVConstant>(rec->getStepRecurrence(se));
      const SCEV *start = rec->getStart();
      if (!step || !isa<SCEVConstant, SCEVUnknown>(start))
        continue;
      propose(&phi, start, step->getAPInt());
    }
    if (!distances.empty()) {
      std::vector<Candidate> bounds;
      recurrenceBounds(bounds, *l, se, /*guardEntry=*/true);
      if (!bounds.empty()) {
        llvm::append_range(out, std::move(distances));
        llvm::append_range(out, std::move(bounds));
      }
    }
    if (!additional)
      continue;
    for (auto &effect : globalSteps(f, l, graph ? *graph : local, cache)) {
      if (!effect.valid)
        continue;
      // Initializers are merely proposed starts. Entry checks reject them
      // if code before the loop has changed the cell.
      auto *initial = effect.global->hasInitializer()
                          ? dyn_cast<ConstantInt>(effect.global->getInitializer())
                          : nullptr;
      const SCEV *start = initial ? se.getSCEV(initial) : nullptr;
      StoreInst *latest = nullptr;
      LoadInst *snapshot = nullptr;
      CallBase *initializer = nullptr;
      Value *assigned = nullptr;
      for (auto *call : calls)
        if (dt.dominates(call, &l->getHeader()->front()) &&
            (!initializer || dt.dominates(initializer, call)))
          if (Value *v = storedByCall(*call, effect.global, cache)) {
            initializer = call;
            assigned = v;
          }
      for (auto *access : accesses[effect.global]) {
        if (!dt.dominates(access, &l->getHeader()->front()))
          continue;
        if (auto *load = dyn_cast<LoadInst>(access)) {
          if (load->getType() == effect.global->getValueType() &&
              (!snapshot || dt.dominates(snapshot, load)))
            snapshot = load;
        } else if (!latest || dt.dominates(latest, access))
          latest = cast<StoreInst>(access);
      }
      if (latest)
        start = latest->getValueOperand()->getType() == effect.global->getValueType()
                    ? se.getSCEV(latest->getValueOperand())
                    : nullptr;
      // A dominating load names the entry value even when different
      // callers initialize the cell differently. Intervening writes can
      // refute this proposal, so keep the original start as well.
      auto proposeStart = [&](const SCEV *start) {
        if (!start || !isa<SCEVConstant, SCEVUnknown>(start))
          return;
        correlatedSteps(out, *l, se, effect, start);
        if (!effect.others.empty())
          return;
        propose(effect.global, start, effect.step, effect.discard, effect.variable);
        if (effect.discard || effect.variable)
          return;
        Value *entry = isa<SCEVConstant>(start) ? cast<SCEVConstant>(start)->getValue()
                                                : cast<SCEVUnknown>(start)->getValue();
        if (!effect.step.isZero() && !effect.step.abs().isPowerOf2())
          proposeRemainders(out, *l, effect.global, entry, {effect.step});
      };
      proposeStart(start);
      if (assigned && se.getSCEV(assigned) != start)
        proposeStart(se.getSCEV(assigned));
      if (snapshot)
        proposeStart(se.getSCEV(snapshot));
    }
  }
  return out;
}

static void recurrenceBounds(std::vector<Candidate> &out, Loop &loop,
                              ScalarEvolution &se, bool guardEntry) {
  Loop *l = &loop;
  BasicBlock *header = l->getHeader();
  auto *branch = dyn_cast<CondBrInst>(header->getTerminator());
  if (!branch)
    return;
  auto *cmp = dyn_cast<ICmpInst>(branch->getCondition());
  if (!cmp || l->contains(branch->getSuccessor(0)) ==
                  l->contains(branch->getSuccessor(1)))
    return;
  for (PHINode &phi : header->phis()) {
    if (!phi.getType()->isIntegerTy())
      continue;
    auto *rec = dyn_cast<SCEVAddRecExpr>(se.getSCEV(&phi));
    if (!rec || rec->getLoop() != l || !rec->isAffine())
      continue;
    auto *step = dyn_cast<SCEVConstant>(rec->getStepRecurrence(se));
    if (!step || !step->getAPInt().isStrictlyPositive())
      continue;
    auto predicate = cmp->getPredicate();
    Value *limit = cmp->getOperand(1);
    if (cmp->getOperand(0) != &phi) {
      if (limit != &phi)
        continue;
      limit = cmp->getOperand(0);
      predicate = ICmpInst::getSwappedPredicate(predicate);
    }
    if (!l->contains(branch->getSuccessor(0)))
      predicate = ICmpInst::getInversePredicate(predicate);
    if (predicate != ICmpInst::ICMP_SLT && predicate != ICmpInst::ICMP_ULT &&
        predicate != ICmpInst::ICMP_SLE && predicate != ICmpInst::ICMP_ULE &&
        predicate != ICmpInst::ICMP_NE)
      continue;
    if (!l->isLoopInvariant(limit))
      continue;
    unsigned w = phi.getType()->getIntegerBitWidth();
    BasicBlock *preheader = l->getLoopPreheader();
    Value *initial = preheader ? phi.getIncomingValueForBlock(preheader) : nullptr;
    bool signedLimit = predicate == ICmpInst::ICMP_SLT || predicate == ICmpInst::ICMP_SLE;
    // A counter starting at unsigned zero is within every unsigned limit
    // on entry. Its modular distance bound still needs the ordinary checks.
    auto *constantStart = dyn_cast_or_null<ConstantInt>(initial);
    bool unsignedZeroStart = constantStart && constantStart->isZero() &&
                             (predicate == ICmpInst::ICMP_ULT || predicate == ICmpInst::ICMP_ULE);
    if (guardEntry && (!initial || w == 1 || (!signedLimit && !unsignedZeroStart)))
      continue;
    APInt one(w, 1);
    auto propose = [&](Value *base, ConstantRange range) {
      Candidate c{header, {{&phi, one}, {base, -one}}, {range}};
      if (guardEntry && signedLimit)
        c.ifSignedLE = std::pair<const Value *, const Value *>{initial, limit};
      out.push_back(std::move(c));
    };
    // These are modular signed differences, not mathematical integers.
    // Entry and preservation checks reject a range crossed by wrapping.
    if (preheader) {
      // The guard can be false at entry for a negative limit. Keep the
      // distance from the counter's start available on that path too.
      out.push_back({header, {{&phi, one}, {phi.getIncomingValueForBlock(preheader), -one}},
                     {ConstantRange(APInt(w, 0), APInt::getSignedMinValue(w))}});
    }
    // A disequality guard may jump past its limit. Preservation must
    // reject the proposed upper bound in that case too.
    APInt upper = step->getAPInt();
    if (predicate == ICmpInst::ICMP_SLE || predicate == ICmpInst::ICMP_ULE)
      ++upper;
    if (upper.isStrictlyPositive())
      propose(limit, ConstantRange(APInt::getSignedMinValue(w), upper));
  }
}

std::vector<Candidate> recurrenceBoundCandidates(const BasicBlock &selected) {
  Function &f = *const_cast<Function *>(selected.getParent());
  DominatorTree dt(f);
  LoopInfo li(dt);
  AssumptionCache ac(f);
  TargetLibraryInfoImpl tlii(f.getParent()->getTargetTriple());
  TargetLibraryInfo tli(tlii);
  ScalarEvolution se(f, tli, ac, dt, li);
  std::vector<Candidate> out;
  for (Loop *l : li.getLoopsInPreorder())
    if (l->getHeader() == &selected)
      recurrenceBounds(out, *l, se, /*guardEntry=*/false);
  return out;
}

} // namespace vereda::analysis
