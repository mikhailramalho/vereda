#include "analysis/recurrences.h"
#include "ir/callee.h"
#include <llvm/ADT/DenseMap.h>
#include <llvm/ADT/SmallPtrSet.h>
#include <llvm/Analysis/AssumptionCache.h>
#include <llvm/Analysis/LoopInfo.h>
#include <llvm/Analysis/ScalarEvolution.h>
#include <llvm/Analysis/ScalarEvolutionExpressions.h>
#include <llvm/Analysis/TargetLibraryInfo.h>
#include <llvm/IR/Dominators.h>
#include <llvm/IR/InstIterator.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/Module.h>
#include <optional>

using namespace llvm;

namespace vereda::analysis {

// Count executions of an instruction in the nested loops of one iteration.
// A store before the exiting test executes once more than the backedge count.
static std::optional<APInt> executions(Instruction &i, Loop *outer, LoopInfo &li, DominatorTree &dt,
                                       ScalarEvolution &se, unsigned width) {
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
    if (!backedges)
      return std::nullopt;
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

static bool constants(Value *v, SmallPtrSetImpl<Value *> &active,
                      SmallVectorImpl<APInt> &out);

struct GlobalStep {
  GlobalVariable *global;
  // Empty for an unrecognized write. Only a single delta is affine.
  SmallVector<APInt, 4> deltas;
};

// Follow direct calls, rejecting recursion and multiple stores to a cell.
// These are proposals only; the step checks their actual memory effects.
static std::vector<GlobalStep> globalSteps(Function &f, Loop *outer,
                                           SmallPtrSetImpl<Function *> &active) {
  if (!active.insert(&f).second) {
    std::vector<GlobalStep> invalid;
    for (GlobalVariable &g : f.getParent()->globals())
      if (g.getValueType()->isIntegerTy())
        invalid.push_back({&g, {}});
    return invalid;
  }
  DominatorTree dt(f);
  LoopInfo li(dt);
  AssumptionCache ac(f);
  TargetLibraryInfoImpl tlii(f.getParent()->getTargetTriple());
  TargetLibraryInfo tli(tlii);
  ScalarEvolution se(f, tli, ac, dt, li);
  // The caller's Loop belongs to another LoopInfo. Match it by its header.
  Loop *scope = outer ? li.getLoopFor(outer->getHeader()) : nullptr;
  DenseMap<GlobalVariable *, unsigned> stores;
  std::vector<GlobalStep> out;
  auto record = [&](Instruction &i, GlobalStep effect) {
    auto &deltas = effect.deltas;
    unsigned w = effect.global->getValueType()->getIntegerBitWidth();
    auto count = executions(i, scope, li, dt, se, w);
    if (!count) {
      // A conditional store or call at this loop depth may be skipped.
      // Do not infer a trip count for a nested loop.
      if (li.getLoopFor(i.getParent()) != scope)
        return;
      deltas.emplace_back(w, 0);
    } else if (!count->isOne()) {
      // Repeated choices can mix strides. Scaling a single choice would
      // miss the mixed sums.
      if (deltas.size() != 1)
        return;
      deltas.front() *= *count;
    }
    out.push_back(std::move(effect));
  };
  for (Instruction &i : instructions(f)) {
    if (scope && !scope->contains(&i))
      continue;
    if (auto *store = dyn_cast<StoreInst>(&i)) {
      auto *g = dyn_cast<GlobalVariable>(store->getPointerOperand()->stripPointerCasts());
      if (!g || !g->getValueType()->isIntegerTy())
        continue;
      ++stores[g];
      if (store->getValueOperand()->getType() != g->getValueType())
        continue;
      auto *add = dyn_cast<BinaryOperator>(store->getValueOperand());
      if (!add || (add->getOpcode() != Instruction::Add && add->getOpcode() != Instruction::Sub) ||
          store->isVolatile() || store->isAtomic())
        continue;
      auto *load = dyn_cast<LoadInst>(add->getOperand(0));
      Value *increment = add->getOperand(1);
      if (!load && add->getOpcode() == Instruction::Add) {
        load = dyn_cast<LoadInst>(add->getOperand(1));
        increment = add->getOperand(0);
      }
      if (!load || load->isVolatile() || load->isAtomic() ||
          load->getPointerOperand()->stripPointerCasts() != g)
        continue;
      GlobalStep effect{g, {}};
      SmallPtrSet<Value *, 16> choices;
      if (!constants(increment, choices, effect.deltas) || effect.deltas.empty())
        continue;
      if (add->getOpcode() == Instruction::Sub)
        for (APInt &d : effect.deltas)
          d = -d;
      record(i, std::move(effect));
    } else if (auto *call = dyn_cast<CallBase>(&i)) {
      Function *callee = ir::calledFunction(*call);
      if (!callee || callee->isDeclaration())
        continue;
      for (auto effect : globalSteps(*callee, nullptr, active)) {
        ++stores[effect.global];
        if (!effect.deltas.empty())
          record(i, std::move(effect));
      }
    }
  }
  active.erase(&f);
  llvm::erase_if(out, [&](const GlobalStep &s) { return stores[s.global] != 1; });
  for (const auto &entry : stores) {
    GlobalVariable *g = entry.first;
    bool found = llvm::any_of(out, [&](const GlobalStep &s) { return s.global == g; });
    if (!found)
      out.push_back({g, {}});
  }
  return out;
}

// Multiplying by 2^(w-k) discards all but the low k bits. Thus this
// equality is exactly (value - start) modulo 2^k = 0, including wraparound.
static void congruence(std::vector<Candidate> &out, BasicBlock *header, Value *value,
                       const SCEV *start, const APInt &step) {
  if (step.isZero() || step[0])
    return;
  unsigned w = step.getBitWidth();
  APInt magnitude = step.isNegative() ? -step : step;
  unsigned bits = magnitude.isPowerOf2() ? magnitude.logBase2() : 1;
  APInt coefficient = APInt::getOneBitSet(w, w - bits);
  Candidate c{header, {{value, coefficient}}, {}};
  APInt right(w, 0);
  if (auto *known = dyn_cast<SCEVConstant>(start))
    right = coefficient * known->getAPInt();
  else
    c.terms.push_back({cast<SCEVUnknown>(start)->getValue(), -coefficient});
  c.allowed.push_back(ConstantRange(right));
  out.push_back(std::move(c));
}

// A conditional increment can merge constants before adding to a counter.
static bool constants(Value *v, SmallPtrSetImpl<Value *> &active,
                      SmallVectorImpl<APInt> &out) {
  if (auto *constant = dyn_cast<ConstantInt>(v)) {
    out.push_back(constant->getValue());
    return true;
  }
  if (!active.insert(v).second)
    return false;
  bool valid = false;
  if (auto *phi = dyn_cast<PHINode>(v)) {
    valid = true;
    for (Value *incoming : phi->incoming_values())
      if (!constants(incoming, active, out)) {
        valid = false;
        break;
      }
  } else if (auto *select = dyn_cast<SelectInst>(v)) {
    valid = constants(select->getTrueValue(), active, out) &&
            constants(select->getFalseValue(), active, out);
  }
  active.erase(v);
  return valid;
}

// Enumerate constant offsets from the header phi through conditional merges.
// An unknown update or a cycle other than the header phi rejects the proposal.
static bool offsets(Value *v, PHINode &phi, Loop &loop, const APInt &offset,
                    SmallPtrSetImpl<Value *> &active,
                    SmallVectorImpl<APInt> &out) {
  if (v == &phi) {
    out.push_back(offset);
    return true;
  }
  auto *i = dyn_cast<Instruction>(v);
  if (!i || !loop.contains(i) || !active.insert(v).second)
    return false;
  bool valid = false;
  if (auto *add = dyn_cast<BinaryOperator>(i)) {
    Value *base = add->getOperand(0);
    if (add->getOpcode() == Instruction::Add ||
        add->getOpcode() == Instruction::Sub) {
      SmallVector<APInt, 4> steps;
      SmallPtrSet<Value *, 16> choices;
      bool known = constants(add->getOperand(1), choices, steps);
      if (!known && add->getOpcode() == Instruction::Add) {
        steps.clear();
        known = constants(base, choices, steps);
        base = add->getOperand(1);
      }
      valid = known;
      if (known)
        for (const APInt &step : steps) {
          APInt delta = add->getOpcode() == Instruction::Sub ? -step : step;
          if (!offsets(base, phi, loop, offset + delta, active, out)) {
            valid = false;
            break;
          }
        }
    }
  } else if (auto *merge = dyn_cast<PHINode>(i)) {
    valid = true;
    for (Value *incoming : merge->incoming_values())
      if (!offsets(incoming, phi, loop, offset, active, out)) {
        valid = false;
        break;
      }
  } else if (auto *select = dyn_cast<SelectInst>(i)) {
    valid = offsets(select->getTrueValue(), phi, loop, offset, active, out) &&
            offsets(select->getFalseValue(), phi, loop, offset, active, out);
  }
  active.erase(v);
  return valid;
}

struct ExitCounter {
  PHINode *phi;
  APInt start;
  APInt step;
  bool signedGuard;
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
  return ExitCounter{phi, start->getAPInt(), step->getAPInt(), signedGuard};
}

std::optional<APInt> constantStep(PHINode &phi, Loop &loop) {
  std::optional<APInt> step;
  for (unsigned n = 0; n < phi.getNumIncomingValues(); ++n) {
    if (!loop.contains(phi.getIncomingBlock(n)))
      continue;
    SmallPtrSet<Value *, 16> active;
    SmallVector<APInt, 4> deltas;
    if (!offsets(phi.getIncomingValue(n), phi, loop,
                 APInt(phi.getType()->getIntegerBitWidth(), 0), active, deltas))
      return std::nullopt;
    for (const APInt &delta : deltas) {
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

static void conditionalBounds(std::vector<Candidate> &out, Loop &loop,
                              const std::optional<ExitCounter> &counter, Value *value,
                              ConstantInt *initial, ArrayRef<APInt> deltas) {
  unsigned w = deltas.front().getBitWidth();
  if (counter && !counter->signedGuard && value != counter->phi && w > 1 &&
      counter->step.getBitWidth() == w && initial &&
      initial->getValue() == counter->start &&
      llvm::any_of(deltas, [&](const APInt &d) { return d != deltas.front(); }) &&
      llvm::all_of(deltas, [&](const APInt &d) {
        return !d.isNegative() && d.ule(counter->step);
      })) {
    // Conditional counters can otherwise admit high-bit modular aliases.
    // Propose both ranges together, but assume neither without checking it.
    ConstantRange nonnegative(APInt(w, 0), APInt::getSignedMinValue(w));
    APInt one(w, 1);
    out.push_back({loop.getHeader(), {{value, one}}, {nonnegative}});
    out.push_back({loop.getHeader(), {{counter->phi, one}, {value, -one}}, {nonnegative}});
  }
}

// Remainders are checked claims, including for unsigned updates that can wrap.
// Signed source values use the same integer IR types. Their unsigned view can
// lose a congruence at zero or on wrapping; the preservation check must reject
// it.
static void remainderCandidates(std::vector<Candidate> &out, Loop &loop,
                                const std::optional<ExitCounter> &counter) {
  for (PHINode &phi : loop.getHeader()->phis()) {
    if (!phi.getType()->isIntegerTy())
      continue;
    unsigned w = phi.getType()->getIntegerBitWidth();
    Value *start = nullptr;
    SmallVector<APInt, 4> deltas;
    bool valid = true;
    for (unsigned n = 0; n < phi.getNumIncomingValues(); ++n) {
      Value *v = phi.getIncomingValue(n);
      if (!loop.contains(phi.getIncomingBlock(n))) {
        if (start && start != v)
          valid = false;
        start = v;
      } else {
        SmallPtrSet<Value *, 16> active;
        if (!offsets(v, phi, loop, APInt(w, 0), active, deltas))
          valid = false;
      }
    }
    if (!valid || !start || deltas.empty())
      continue;
    bool hasModulus = proposeRemainders(out, loop, &phi, start, deltas);
    auto *initial = dyn_cast<ConstantInt>(start);
    if (counter && counter->signedGuard && counter->phi != &phi &&
        counter->phi->getType() == phi.getType() && counter->step.isOne() &&
        llvm::is_contained(deltas, APInt(w, 0)) && llvm::is_contained(deltas, APInt(w, 1)) &&
        llvm::all_of(deltas, [](const APInt &d) { return d.isZero() || d.isOne(); })) {
      // The conditional counter advances at most once per outer iteration.
      // Both distances are modular: entry and preservation must rule out
      // wraparound before the inner loop may rely on the outer start.
      APInt one(w, 1);
      ConstantRange nonnegative(APInt(w, 0), APInt::getSignedMinValue(w));
      out.push_back({loop.getHeader(), {{&phi, one}, {start, -one}}, {nonnegative}});
      out.push_back({loop.getHeader(), {{counter->phi, one}, {&phi, -one}, {start, one}},
                     {nonnegative.add(counter->start)}});
    }
    if (hasModulus && llvm::any_of(deltas, [](const APInt &d) { return d.isZero(); }))
      conditionalBounds(out, loop, counter, &phi, initial, deltas);
  }
}

static void recurrenceBounds(std::vector<Candidate> &out, Loop &loop,
                              ScalarEvolution &se, bool guardEntry);

std::vector<Candidate> recurrenceCandidates(Function &f, bool additional) {
  if (f.isDeclaration())
    return {};
  DominatorTree dt(f);
  LoopInfo li(dt);
  AssumptionCache ac(f);
  TargetLibraryInfoImpl tlii(f.getParent()->getTargetTriple());
  TargetLibraryInfo tli(tlii);
  ScalarEvolution se(f, tli, ac, dt, li);
  std::vector<Candidate> out;
  for (Loop *l : li.getLoopsInPreorder()) {
    auto counter = additional ? exitCounter(*l, se) : std::nullopt;
    if (additional)
      remainderCandidates(out, *l, counter);
    struct Recurrence {
      Value *value;
      const SCEV *start;
      APInt step;
    };
    DenseMap<unsigned, Recurrence> first; // by width
    std::vector<Candidate> distances;
    auto propose = [&](Value *value, const SCEV *start, const APInt &stride) {
      unsigned w = stride.getBitWidth();
      if (additional)
        congruence(out, l->getHeader(), value, start, stride);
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
      auto [base, fresh] = first.try_emplace(w, Recurrence{value, start, stride});
      if (fresh || (additional && !isa<GlobalVariable>(value)))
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
      add(base->second.value, base->second.start, stride);
      add(value, start, -base->second.step);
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
    SmallPtrSet<Function *, 8> active;
    for (auto &effect : globalSteps(f, l, active)) {
      if (effect.deltas.empty())
        continue;
      // Initializers are merely proposed starts. Entry checks reject them
      // if code before the loop has changed the cell.
      auto *initial = effect.global->hasInitializer()
                          ? dyn_cast<ConstantInt>(effect.global->getInitializer())
                          : nullptr;
      const SCEV *start = initial ? se.getSCEV(initial) : nullptr;
      StoreInst *latest = nullptr;
      for (Instruction &i : instructions(f)) {
        auto *store = dyn_cast<StoreInst>(&i);
        if (!store || store->getPointerOperand()->stripPointerCasts() != effect.global ||
            !dt.dominates(store, &l->getHeader()->front()))
          continue;
        if (!latest || dt.dominates(latest, store))
          latest = store;
      }
      if (latest)
        start = latest->getValueOperand()->getType() == effect.global->getValueType()
                    ? se.getSCEV(latest->getValueOperand())
                    : nullptr;
      if (start && isa<SCEVConstant, SCEVUnknown>(start)) {
        auto &deltas = effect.deltas;
        if (deltas.size() == 1) {
          propose(effect.global, start, deltas.front());
          if (deltas.front().isZero() || deltas.front().abs().isPowerOf2())
            continue;
        }
        Value *entry = isa<SCEVConstant>(start) ? cast<SCEVConstant>(start)->getValue()
                                                : cast<SCEVUnknown>(start)->getValue();
        size_t firstClaim = out.size();
        if (proposeRemainders(out, *l, effect.global, entry, deltas))
          conditionalBounds(out, *l, counter, effect.global, dyn_cast<ConstantInt>(entry), deltas);
        if (deltas.size() > 1)
          for (size_t n = firstClaim; n < out.size(); ++n)
            out[n].conditionalGlobal = true;
      }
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
