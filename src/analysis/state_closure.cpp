#include "analysis/state_closure.h"
#include "analysis/candidates.h"
#include "analysis/numerical.h"
#include "ir/callee.h"
#include "llvm/ADT/BitVector.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/SetVector.h"
#include "llvm/Analysis/CFG.h"
#include "llvm/IR/Dominators.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/Module.h"
#include <deque>
#include <map>
#include <memory>
#include <set>
#include <vector>

using namespace llvm;

namespace vereda::analysis {
namespace {

// Facts combine a wrapped range [lo, hi) with an optional symbolic
// input plus a modular offset. An offset alone is a constant. Missing
// facts stand for all bit patterns. The input names a fresh call result
// or the representative of a difference class at the current header.
struct Fact {
  ConstantInt *offset = nullptr;
  Value *input = nullptr;
  ConstantInt *lo = nullptr, *hi = nullptr;
  Fact(ConstantInt *k = nullptr, Value *v = nullptr) : offset(k), input(v) {}
  ConstantInt *constant() const { return input ? nullptr : offset; }
  ConstantRange range(unsigned bits) const {
    if (lo)
      return ConstantRange(lo->getValue(), hi->getValue());
    if (constant())
      return ConstantRange(offset->getValue());
    return ConstantRange::getFull(bits);
  }
  static Fact from(LLVMContext &ctx, const ConstantRange &r) {
    Fact f;
    if (auto *c = r.getSingleElement())
      f.offset = ConstantInt::get(ctx, *c);
    else if (!r.isFullSet() && !r.isEmptySet()) {
      f.lo = ConstantInt::get(ctx, r.getLower());
      f.hi = ConstantInt::get(ctx, r.getUpper());
    }
    return f;
  }
  auto operator<=>(const Fact &) const = default;
};
using Values = DenseMap<Value *, Fact>;
constexpr size_t MaxSavedFacts = 500000;

// Forks share a prefix. A null value starts a fresh invocation. Later
// restrictions on any affine copy update that invocation only. The log is
// outside the closure key and has no bearing on coverage or a proof.
struct InputLog {
  struct Entry {
    size_t parent;
    CallInst *site;
    ConstantInt *value;
  };
  std::vector<Entry> entries;

  void recover(size_t index, unsigned visits, ClosurePath &out) const {
    ClosurePath path;
    path.visits = visits;
    DenseMap<CallInst *, ConstantInt *> values;
    while (index) {
      auto [parent, site, value] = entries[index - 1];
      if (value)
        values.try_emplace(site, value);
      else {
        auto *input = values.lookup(site);
        if (!input)
          input = ConstantInt::get(cast<IntegerType>(site->getType()), 0);
        path.inputs.emplace_back(site, input);
        values.erase(site);
      }
      index = parent;
    }
    std::reverse(path.inputs.begin(), path.inputs.end());
    out = std::move(path);
  }
};

struct State {
  Instruction *pc;
  Values globals, locals;
  // Only live values need to survive a call. Saving the DenseMap directly
  // would retain its pre-projection allocation even for an empty frame.
  using Saved = std::vector<std::pair<Value *, Fact>>;
  std::vector<std::pair<CallInst *, Saved>> stack;
  DenseMap<Function *, unsigned> active;
  size_t suspended = 0;

  State(Function &entry, InputLog &inputs)
      : pc(&entry.getEntryBlock().front()), log(&inputs) {
    active[&entry] = 1;
  }

  bool suspend(CallInst *site, Function *callee) {
    suspended += 1 + locals.size();
    if (suspended > MaxSavedFacts)
      return false;
    ++active[callee];
    // Each distinct function on this path contributes one acyclic activation.
    // Retain the recursion guard only for extra simultaneous activations.
    stack.emplace_back(site, Saved(locals.begin(), locals.end()));
    return stack.size() + 1 - active.size() <= 32;
  }

  void resume(Function *callee, Fact value) {
    auto &[site, saved] = stack.back();
    if (!--active[callee])
      active.erase(callee);
    suspended -= 1 + saved.size();
    locals = Values(saved.begin(), saved.end());
    locals[site] = value;
    pc = site->getNextNode();
    stack.pop_back();
  }

  InputLog *log;
  size_t history = 0;
  unsigned visits = 0;

  void record(CallInst *site, ConstantInt *value) {
    if (!log)
      return;
    // Limit optional replay storage independently of the proof.
    if (log->entries.size() >= MaxSavedFacts) {
      log = nullptr;
      return;
    }
    log->entries.push_back({history, site, value});
    history = log->entries.size();
  }

  Fact read(Value *v) const {
    if (auto *c = dyn_cast<ConstantInt>(v))
      return c;
    return locals.lookup(v);
  }

  // Restrict a snapshot and its still-equal copies, never a memory cell
  // merely because the snapshot was loaded from that cell. Symbol plus
  // modular offset identifies equality even across saved caller frames.
  bool assume(Value *v, ConstantInt *c, ICmpInst::Predicate pred) {
    Fact source = read(v);
    auto allowed = ConstantRange::makeAllowedICmpRegion(
        pred, ConstantRange(c->getValue()));
    auto narrowed = source.range(c->getBitWidth()).intersectWith(allowed);
    return propagate(v, source, narrowed);
  }

  bool propagate(Value *v, Fact source, const ConstantRange &narrowed) {
    if (narrowed.isEmptySet())
      return false;
    auto restrict = [&](Fact &f) {
      if (!source.input || f.input != source.input)
        return;
      auto shifted = narrowed.add(
          ConstantRange(f.offset->getValue() - source.offset->getValue()));
      auto range = f.range(narrowed.getBitWidth()).intersectWith(shifted);
      auto next = Fact::from(v->getContext(), range);
      if (!next.constant()) {
        next.input = f.input;
        next.offset = f.offset;
      }
      f = next;
    };
    if (source.input) {
      if (auto *site = dyn_cast<CallInst>(source.input))
        record(site, ConstantInt::get(v->getContext(), narrowed.getLower() - source.offset->getValue()));
      for (auto &item : globals)
        restrict(item.second);
      for (auto &item : locals)
        restrict(item.second);
      for (auto &frame : stack)
        for (auto &item : frame.second)
          restrict(item.second);
    }
    // Only values with one value per evaluation can be narrowed: the encoder
    // gives undef a fresh symbol at every use.
    if (!source.input && isa<Instruction, Argument>(v))
      locals[v] = Fact::from(v->getContext(), narrowed);
    return true;
  }

  void fresh(CallInst *call) {
    // Invalidate copies from a previous invocation before reusing the
    // symbolic name. Otherwise two unrelated inputs could compare equal.
    auto forget = [call](auto &v) {
      for (auto &item : v)
        if (item.second.input == call)
          item.second = {};
    };
    forget(globals);
    forget(locals);
    for (auto &frame : stack)
      forget(frame.second);
    record(call, nullptr);
    locals[call] = Fact(ConstantInt::get(cast<IntegerType>(call->getType()), 0), call);
  }

  void jump(BasicBlock *to) {
    SmallVector<std::pair<PHINode *, Fact>, 4> incoming;
    for (PHINode &p : to->phis())
      incoming.emplace_back(&p, read(p.getIncomingValueForBlock(pc->getParent())));
    for (auto [p, value] : incoming)
      locals[p] = value;
    pc = &*to->getFirstNonPHIIt();
  }


};

// The key includes suspended callers, since their saved values and return
// locations affect what happens after a loop exits.
using Key = std::vector<std::pair<Value *, Fact>>;
void append(Key &key, const auto &values) {
  auto start = key.size();
  for (auto [v, c] : values)
    if (c.offset || c.lo)
      key.emplace_back(v, c);
  llvm::sort(key.begin() + start, key.end());
}

// Backward SSA liveness is only a projection: a value is discarded when
// no continuation can read it. Include every phi operand on every incoming
// edge; this deliberately retains more than edge-sensitive liveness would.
// Memory facts are separate and are never removed by this projection.
class Liveness {
  using Live = SmallPtrSet<Value *, 16>;
  struct Block {
    Live out;
    DenseMap<Value *, Instruction *> lastUse;
  };
  DenseMap<BasicBlock *, Block> blocks;

public:
  void scan(Function &f) {
    DenseMap<BasicBlock *, Live> entry;
    SetVector<BasicBlock *> pending;
    for (BasicBlock &bb : f) {
      auto &block = blocks[&bb];
      auto &in = entry[&bb];
      for (Instruction &i : llvm::reverse(bb)) {
        in.erase(&i);
        auto use = [&](Value *v) {
          if (isa<Instruction, Argument>(v)) {
            in.insert(v);
            block.lastUse.try_emplace(v, &i);
          }
        };
        // Edge transfer also reads comparison operands for refinement.
        if (auto *br = dyn_cast<CondBrInst>(&i))
          if (auto *cmp = dyn_cast<ICmpInst>(br->getCondition()))
            for (Value *v : cmp->operands())
              use(v);
        for (Value *v : i.operands())
          use(v);
      }
      // Even a phi operand defined in this block is read on entry from
      // a back edge. Propagate it to predecessors despite the local kill.
      for (PHINode &phi : bb.phis())
        for (Value *v : phi.incoming_values())
          if (isa<Instruction, Argument>(v))
            in.insert(v);
      pending.insert(&bb);
    }
    while (!pending.empty()) {
      BasicBlock *bb = pending.pop_back_val();
      for (BasicBlock *pred : predecessors(bb)) {
        auto &out = blocks[pred].out;
        auto &in = entry[pred];
        for (Value *v : entry[bb]) {
          auto *def = dyn_cast<Instruction>(v);
          if (out.insert(v).second && (!def || def->getParent() != pred) &&
              in.insert(v).second)
            pending.insert(pred);
        }
      }
    }
  }

  void project(Values &values, Instruction *pc) const {
    // Projection occurs after phi transfer. A same-block definition
    // must precede pc, and its last use must still be ahead or live out.
    auto *bb = pc->getParent();
    const auto &block = blocks.find(bb)->second;
    values.remove_if([&](const auto &item) {
      auto *def = dyn_cast<Instruction>(item.first);
      if (def && def->getParent() == bb && !def->comesBefore(pc))
        return true;
      if (block.out.contains(item.first))
        return false;
      auto *last = block.lastUse.lookup(item.first);
      return !last || last->comesBefore(pc);
    });
  }
};

// Arithmetic cells are widened independently for each control tuple.
// Input symbols stay exact, including those passed through a helper.
bool counter(Value *v) {
  if (auto *g = dyn_cast<GlobalVariable>(v))
    return llvm::any_of(g->users(), [&](User *u) {
      auto *st = dyn_cast<StoreInst>(u);
      return st && st->getPointerOperand() == g && isa<BinaryOperator>(st->getValueOperand());
    });
  auto *p = dyn_cast<PHINode>(v);
  return p && p->getType()->isIntegerTy() &&
         llvm::any_of(p->incoming_values(), [](Value *a) { return isa<BinaryOperator>(a); });
}

unsigned width(Value *v) {
  auto *g = dyn_cast<GlobalVariable>(v);
  return (g ? g->getValueType() : v->getType())->getIntegerBitWidth();
}

using Numbers = std::map<Value *, Fact>;
std::optional<ConstantRange> delta(Fact a, Fact b) {
  if (!a.offset || !b.offset || a.input != b.input)
    return {};
  return ConstantRange(a.offset->getValue() - b.offset->getValue());
}

struct Summary {
  BasicBlock *header = nullptr;
  std::map<Value *, ConstantRange> ranges, regions;
  numerical::SparseDifferences<Value *> differences;
  unsigned visits = 0;

  // The initial point seeds exact modular differences. On later visits
  // we may only weaken these relations. Materialize singleton differences
  // as copies of a common arbitrary word plus an offset.
  bool include(const Numbers &incoming) {
    if (!visits++) {
      // Only facts sharing a width and a symbolic source can have an
      // exact delta. Preserve insertion order within each class and stop
      // seeding pairs when the sparse domain can no longer retain them.
      DenseMap<std::pair<unsigned, Value *>, SmallVector<Value *, 4>> peers;
      for (auto [v, f] : incoming) {
        if (f.offset && !differences.full()) {
          auto &group = peers[{width(v), f.input}];
          for (Value *u : group) {
            differences.relate(v, u, *delta(f, incoming.at(u)));
            if (differences.full())
              break;
          }
          group.push_back(v);
        }
        ranges.emplace(v, f.range(width(v)));
      }
      return false;
    }
    auto policy =
        visits <= 3 ? numerical::WidenPolicy::JoinOnly : numerical::WidenPolicy::UnsignedExtrema;
    bool changed = differences.joinWith(
        [&](Value *a, Value *b) { return delta(incoming.at(a), incoming.at(b)); }, policy);
    for (auto &[v, r] : ranges) {
      auto next = numerical::joinOrWiden(r, incoming.at(v).range(width(v)), policy);
      if (auto bound = regions.find(v); bound != regions.end())
        next = next.intersectWith(bound->second, ConstantRange::Unsigned);
      changed |= next != r;
      r = next;
    }
    return !changed;
  }

  void restore(State &s) const {
    auto slot = [&](Value *v) -> Fact & {
      return isa<GlobalVariable>(v) ? s.globals[v] : s.locals[v];
    };
    for (const auto &[v, r] : ranges) {
      auto &f = slot(v);
      f = Fact::from(v->getContext(), r);
      if (f.constant())
        continue;
      f.input = v;
      f.offset = ConstantInt::get(IntegerType::get(v->getContext(), width(v)), 0);
      for (auto [p, d] : differences.pairs) {
        if (p.second != v || !d.isSingleElement())
          continue;
        auto first = slot(p.first);
        if (first.input) {
          f.input = first.input;
          f.offset =
              ConstantInt::get(v->getContext(), first.offset->getValue() - *d.getSingleElement());
          break;
        }
      }
    }
  }
};

// A possible error can stop exploration before closure. Propose the
// observed control disjunction to the ordinary initiation and preservation
// checks. Encode a small tuple as a sum of disjoint zero-extended fields
// so the existing finite-set candidate needs no new solver operation.
void propose(const std::map<Key, Summary> &seen, Module &m, std::vector<Candidate> &out) {
  std::map<BasicBlock *, std::vector<const Key *>> rows;
  for (auto &[key, summary] : seen)
    rows[summary.header].push_back(&key);
  for (auto &[header, keys] : rows) {
    if (keys.size() < 2)
      continue;
    // Several states can project to the same control tuple. Collect
    // columns in one pass over the saved facts rather than searching
    // every key for every global.
    DenseMap<Value *, SmallVector<ConstantInt *, 4>> columns;
    for (const Key *key : keys)
      for (auto [v, f] : *key)
        if (isa<GlobalVariable>(v) && f.constant())
          columns[v].push_back(f.constant());
    std::vector<APInt> tuples(keys.size(), APInt(64, 0));
    Candidate c{header, {}, {}};
    unsigned shift = 0;
    for (auto &g : m.globals()) {
      if (g.isConstant() || !g.getValueType()->isIntegerTy() || width(&g) + shift > 64)
        continue;
      auto it = columns.find(&g);
      if (it == columns.end() || it->second.size() != keys.size() || llvm::all_equal(it->second))
        continue;
      c.terms.emplace_back(&g, APInt::getOneBitSet(64, shift));
      for (size_t n = 0; n < tuples.size(); ++n)
        tuples[n] |= it->second[n]->getValue().zextOrTrunc(64).shl(shift);
      shift += width(&g);
    }
    if (c.terms.size() < 2)
      continue;
    c.zeroExtendTerms = true;
    llvm::sort(tuples, [](const APInt &a, const APInt &b) { return a.ult(b); });
    tuples.erase(std::unique(tuples.begin(), tuples.end()), tuples.end());
    // Bound the formula size, not the number of states considered.
    if (tuples.size() > 64)
      continue;
    for (auto &v : tuples)
      c.allowed.emplace_back(v);
    out.push_back(std::move(c));
  }
}

bool scalar(GlobalVariable *g, Type *t) {
  return g && g->hasDefinitiveInitializer() && !g->getAddressSpace() && !g->isThreadLocal() &&
         !g->getName().starts_with("__vereda_") && g->getValueType() == t && t->isIntegerTy() &&
         t->getIntegerBitWidth() % 8 == 0;
}

// Index a pure acyclic entry region by necessary conditions on each
// argument or scalar global. Correlations can be lost at joins, so skip
// the region only if one exit remains possible. Otherwise interpret it.
struct Dispatch {
  struct Variable {
    Value *source;
    DenseMap<ConstantInt *, unsigned> cases;
  };
  std::vector<Variable> vars;
  std::vector<BasicBlock *> exits;
  std::vector<BitVector> masks;
  BasicBlock *select(const State &s, unsigned &steps) const {
    if (exits.empty())
      return nullptr;
    BitVector possible(exits.size(), true);
    unsigned words = (exits.size() + 63) / 64;
    unsigned offset = 0;
    for (const auto &var : vars) {
      Fact fact = isa<GlobalVariable>(var.source) ? s.globals.lookup(var.source)
                                                 : s.read(var.source);
      if (fact.constant()) {
        possible &= masks[offset + var.cases.lookup(fact.constant())];
        steps += words;
      }
      offset += var.cases.size() + 1;
    }
    if (possible.count() != 1)
      return nullptr;
    return exits[possible.find_first()];
  }

  bool build(Function &f, const SmallPtrSetImpl<const BasicBlock *> &headers,
             size_t &remaining) {
    struct Test {
      unsigned rank, value;
      BasicBlock *yes, *no;
    };
    DenseMap<Value *, unsigned> ranks;
    auto test = [&](BasicBlock *bb) -> std::optional<Test> {
      if (auto *jump = dyn_cast<UncondBrInst>(&bb->front())) {
        auto *dest = jump->getSuccessor(0);
        return Test{0, 0, dest, dest};
      }
      auto *br = dyn_cast<CondBrInst>(bb->getTerminator());
      if (!br)
        return {};
      auto *cmp = dyn_cast<ICmpInst>(br->getCondition());
      if (!cmp || !cmp->isEquality() || !cmp->hasOneUse() || cmp->getNextNode() != br)
        return {};
      Value *v = cmp->getOperand(0);
      auto *c = dyn_cast<ConstantInt>(cmp->getOperand(1));
      if (!c) {
        c = dyn_cast<ConstantInt>(v);
        v = cmp->getOperand(1);
      }
      if (!c)
        return {};
      if (auto *load = dyn_cast<LoadInst>(v)) {
        auto *g = dyn_cast<GlobalVariable>(load->getPointerOperand());
        if (load != &bb->front() || load->getNextNode() != cmp || !load->hasOneUse() ||
            !load->isSimple() || !scalar(g, load->getType()))
          return {};
        v = g;
      } else if (!isa<Argument>(v) || cmp != &bb->front())
        return {};
      auto [it, fresh] = ranks.try_emplace(v, ranks.size());
      if (fresh)
        vars.push_back({v, DenseMap<ConstantInt *, unsigned>()});
      auto &cases = vars[it->second].cases;
      unsigned slot = cases.try_emplace(c, cases.size() + 1).first->second;
      bool ne = cmp->getPredicate() == ICmpInst::ICMP_NE;
      return Test{it->second, slot, br->getSuccessor(ne), br->getSuccessor(!ne)};
    };
    DenseMap<BasicBlock *, unsigned> ids;
    DenseMap<BasicBlock *, Test> tests;
    SmallVector<BasicBlock *> work{&f.getEntryBlock()}, order;
    while (!work.empty()) {
      BasicBlock *b = work.back();
      if (ids.contains(b)) {
        work.pop_back();
        continue;
      }
      if (headers.contains(b) || isa<PHINode>(b->front()))
        return false;
      if (!tests.contains(b)) {
        auto t = test(b);
        // Keep the incoming edge to a phi and every loop entry explicit.
        auto boundary = [&](BasicBlock *dest) {
          return headers.contains(dest) || isa<PHINode>(dest->front());
        };
        if (!t || boundary(t->yes) || boundary(t->no)) {
          if (b == &f.getEntryBlock())
            return false;
          ids[b] = exits.size();
          exits.push_back(b);
          work.pop_back();
          continue;
        }
        tests[b] = *t;
      }
      Test t = tests.lookup(b);
      if (!ids.contains(t.yes) || !ids.contains(t.no)) {
        auto *child = ids.contains(t.yes) ? t.no : t.yes;
        if (tests.contains(child))
          return false;
        work.push_back(child);
        continue;
      }
      order.push_back(b);
      ids[b] = 0;
      work.pop_back();
    }

    if (vars.empty())
      return false;
    // One bit per tested value plus the complement for each variable.
    unsigned n = exits.size();
    std::vector<unsigned> offset;
    unsigned width = 0;
    for (auto &v : vars) {
      offset.push_back(width);
      width += v.cases.size() + 1;
    }
    size_t words = size_t(width) * ((n + 63) / 64);
    if (words > remaining || (n + order.size()) * ((width + 63) / 64) > MaxSavedFacts)
      return false;
    remaining -= words;
    std::vector<BitVector> allowed(n + order.size(), BitVector(width));
    for (unsigned i = 0; i < order.size(); ++i)
      ids[order[i]] = n + i;
    // Propagate possible values in topological order. An equality
    // restricts only its own variable. A join unions the incoming sets.
    allowed.back().set();
    for (BasicBlock *b : llvm::reverse(order)) {
      Test t = tests.lookup(b);
      auto &values = allowed[ids.lookup(b)];
      if (t.yes == t.no) {
        allowed[ids.lookup(t.yes)] |= values;
        continue;
      }
      unsigned begin = offset[t.rank], pos = begin + t.value;
      auto yes = values;
      yes.reset(begin, pos);
      yes.reset(pos + 1, begin + vars[t.rank].cases.size() + 1);
      allowed[ids.lookup(t.yes)] |= yes;
      values.reset(pos);
      allowed[ids.lookup(t.no)] |= values;
    }
    // Transpose once, so one intersection per known scalar suffices.
    masks.assign(width, BitVector(n));
    for (unsigned k = 0; k < n; ++k)
      for (int v : allowed[k].set_bits())
        masks[v].set(k);
    return true;
  }
};

bool explore(Function &entry, std::vector<Candidate> *proposals, bool &abstracted,
             ClosurePath &path) {
  Module &m = *entry.getParent();
  InputLog log;
  State initial(entry, log);
  unsigned mutableScalars = 0;
  for (auto &g : m.globals())
    if (scalar(&g, g.getValueType())) {
      initial.globals[&g] = dyn_cast<ConstantInt>(g.getInitializer());
      mutableScalars += !g.isConstant();
    }
  // Reserve the extra pass for interacting state variables and fresh inputs.
  if (mutableScalars < 2 || !llvm::any_of(m, [](const Function &f) {
        return f.isDeclaration() && f.getName().starts_with("__VERIFIER_nondet_") &&
               f.arg_empty() && f.getReturnType()->isIntegerTy();
      }))
    return false;

  SmallPtrSet<const BasicBlock *, 8> headers;
  SmallPtrSet<Function *, 8> scanned;
  DenseMap<Function *, std::unique_ptr<DominatorTree>> trees;
  DenseMap<Function *, Dispatch> dispatch;
  size_t remaining = MaxSavedFacts;
  Liveness liveness;
  auto scan = [&](Function *f) {
    if (scanned.insert(f).second) {
      liveness.scan(*f);
      SmallVector<std::pair<const BasicBlock *, const BasicBlock *>, 4> edges;
      FindFunctionBackedges(*f, edges);
      for (auto edge : edges)
        headers.insert(edge.second);
      if (!dispatch[f].build(*f, headers, remaining))
        dispatch[f] = {};
    }
  };
  scan(&entry);
  SmallPtrSet<Value *, 16> counters;
  for (const auto &[g, f] : initial.globals)
    if (counter(g))
      counters.insert(g);
  // Guard constants define a finite partition of each arithmetic cell.
  // Keep the unsigned zero boundary so each region is an unsigned interval.
  std::map<Value *, SmallVector<APInt, 8>> cuts;
  for (Function &f : m)
    for (BasicBlock &bb : f)
      for (PHINode &phi : bb.phis())
        if (counter(&phi))
          counters.insert(&phi);
  for (Function &f : m)
    for (BasicBlock &bb : f)
      for (Instruction &inst : bb)
        if (auto *cmp = dyn_cast<ICmpInst>(&inst)) {
          Value *value = cmp->getOperand(0);
          auto pred = cmp->getPredicate();
          auto *c = dyn_cast<ConstantInt>(cmp->getOperand(1));
          if (!c) {
            c = dyn_cast<ConstantInt>(value);
            value = cmp->getOperand(1);
            pred = ICmpInst::getSwappedPredicate(pred);
          }
          Value *cell = nullptr;
          if (auto *load = dyn_cast<LoadInst>(value)) {
            auto *g = dyn_cast<GlobalVariable>(load->getPointerOperand());
            if (scalar(g, load->getType()) && counters.contains(g))
              cell = g;
          } else if (isa<PHINode>(value) && counters.contains(value))
            cell = value;
          if (!c || !cell)
            continue;
          auto &points = cuts[cell];
          points.push_back(APInt(c->getBitWidth(), 0));
          auto allowed = ConstantRange::makeAllowedICmpRegion(pred, ConstantRange(c->getValue()));
          if (!allowed.isFullSet() && !allowed.isEmptySet()) {
            points.push_back(allowed.getLower());
            points.push_back(allowed.getUpper());
          }
        }
  for (auto &[v, points] : cuts) {
    llvm::sort(points, [](const APInt &a, const APInt &b) { return a.ult(b); });
    points.erase(std::unique(points.begin(), points.end()), points.end());
  }
  std::map<Key, Summary> seen;
  // When widening suggested a possible error, try new combinations of
  // guard regions before revisiting a region with different exact values.
  // This key only controls order. Coverage still needs the full key above.
  std::set<Key> scheduled;
  auto firstInRegion = [&](Key &key) {
    for (auto &[v, f] : key) {
      if (!f.constant() || !counters.contains(v))
        continue;
      auto it = cuts.find(v);
      if (it == cuts.end()) {
        f = {};
        continue;
      }
      // Each sorted list begins at unsigned zero.
      auto upper = llvm::upper_bound(it->second, f.constant()->getValue(),
                                     [](const APInt &a, const APInt &b) { return a.ult(b); });
      f = ConstantInt::get(m.getContext(), *std::prev(upper));
    }
    return scheduled.insert(std::move(key)).second;
  };
  std::deque<State> deferred;
  bool trackEdges = true;
  // Within a depth-first traversal each pending alternative needs only
  // the length of the shared edge prefix and its own successor. Keep
  // one active route outside the coverage key and the input budget.
  decltype(path.edges) edges;
  struct Pending {
    State state;
    size_t depth;
    BasicBlock *successor = nullptr;
  };
  std::vector<Pending> pending;
  pending.emplace_back(std::move(initial), 0);
  constexpr unsigned MaxSteps = 50000000, MaxPending = 2048;
  unsigned steps = 0;
  size_t saved = 0, copied = 0;
  // Charge the whole live stack before forking, including values we
  // currently know nothing about. Large switches can otherwise multiply
  // a large caller state before we even reach a loop header.
  auto affordable = [&](State &s, size_t copies) {
    liveness.project(s.locals, s.pc);
    size_t size = 1 + s.globals.size() + s.locals.size() + s.suspended;
    copied += copies * size;
    return copied <= 1000000;
  };
  // Every successor is explored, covered by a previous header summary,
  // or forces fallback to ordinary BMC.
  while (!pending.empty() || !deferred.empty()) {
    bool resume = pending.empty();
    if (resume) {
      // The depth-first prefix is gone. The persistent input log still
      // describes this path, so replay without the optional edge check.
      trackEdges = false;
      pending.emplace_back(std::move(deferred.front()), 0);
      deferred.pop_front();
    }
    auto [s, depth, successor] = std::move(pending.back());
    pending.pop_back();
    edges.resize(depth);
    auto take = [&](BasicBlock *to) {
      if (trackEdges && s.log && edges.size() < MaxSavedFacts)
        edges.emplace_back(s.pc, to);
      s.jump(to);
    };
    if (successor)
      take(successor);
    while (Instruction *i = s.pc) {
      if (++steps > MaxSteps || pending.size() + deferred.size() > MaxPending)
        return false;
      // A deferred header has already been entered and checked for coverage.
      if (resume)
        resume = false;
      else if (headers.contains(i->getParent()) &&
               i->getIterator() == i->getParent()->getFirstNonPHIIt()) {
        ++s.visits;
        // Only arguments, incoming phis and dominating definitions
        // can still be live from the previous iteration.
        auto &dt = trees[i->getFunction()];
        if (!dt)
          dt = std::make_unique<DominatorTree>(*i->getFunction());
        s.locals.remove_if([&](const auto &item) {
          auto *def = dyn_cast<Instruction>(item.first);
          return def && (def->getParent() == i->getParent()
                             ? !isa<PHINode>(def)
                             : !dt->dominates(def->getParent(), i->getParent()));
        });
        liveness.project(s.locals, i);
        std::map<Value *, ConstantRange> regions;
        if (proposals)
          for (auto &[v, points] : cuts) {
            auto &facts = isa<GlobalVariable>(v) ? s.globals : s.locals;
            auto found = facts.find(v);
            if (found == facts.end())
              continue;
            auto fact = found->second;
            if (isa_and_nonnull<CallInst>(fact.input) || points.size() < 2)
              continue;
            SmallVector<std::pair<ConstantRange, ConstantRange>, 8> parts;
            for (size_t n = 0; n < points.size(); ++n) {
              ConstantRange region(points[n], points[(n + 1) % points.size()]);
              auto part = fact.range(width(v)).intersectWith(region, ConstantRange::Unsigned);
              if (!part.isEmptySet())
                parts.emplace_back(region, part);
            }
            if (parts.empty())
              return false;
            if (parts.size() > 1) {
              if (!affordable(s, parts.size() - 1))
                return false;
              for (size_t n = 1; n < parts.size(); ++n) {
                auto &other = pending.emplace_back(s, edges.size()).state;
                (isa<GlobalVariable>(v) ? other.globals : other.locals)[v] =
                    Fact::from(m.getContext(), parts[n].second);
              }
              facts[v] = Fact::from(m.getContext(), parts.front().second);
            }
            regions.emplace(v, parts.front().first);
          }
        Numbers numbers;
        auto project = [&](auto &facts, bool current) {
          for (auto &[v, f] : facts) {
            if (proposals && current && counters.contains(v) &&
                !isa_and_nonnull<CallInst>(f.input)) {
              numbers.emplace(v, f);
              f = {};
            } else if (f.input && !isa<CallInst>(f.input)) {
              // No relation to a previous generation of a numeric symbol
              // may survive when its name is reused at a loop header.
              f.input = f.offset = nullptr;
            }
          }
        };
        project(s.globals, true);
        project(s.locals, true);
        Key key;
        append(key, s.globals);
        for (auto &[v, region] : regions)
          key.emplace_back(v, Fact::from(m.getContext(), region));
        for (auto &[caller, values] : s.stack) {
          project(values, false);
          key.emplace_back(caller, nullptr);
          append(key, values);
        }
        key.emplace_back(i, nullptr);
        append(key, s.locals);
        auto &summary = seen[key];
        if (!summary.visits) {
          saved += key.size() + numbers.size();
          if (saved > MaxSavedFacts || seen.size() > 4096)
            return false;
        }
        summary.header = i->getParent();
        if (!summary.visits)
          summary.regions = std::move(regions);
        abstracted |= !numbers.empty();
        if (summary.ranges.size() != numbers.size() && summary.visits)
          return false;
        for (auto &[v, f] : numbers)
          if (summary.visits && !summary.ranges.contains(v))
            return false;
        if (summary.include(numbers))
          break;
        summary.restore(s);
        // Without arithmetic widening, explore exact header states in
        // layers after a shortcut. Replay then needs fewer loop visits.
        if ((!trackEdges && counters.empty() && s.log) ||
            (!proposals && !path.inputs.empty() && !firstInRegion(key))) {
          if (!affordable(s, 1))
            return false;
          deferred.push_back(std::move(s));
          break;
        }
      }
      if (auto *b = dyn_cast<UncondBrInst>(i)) {
        s.jump(b->getSuccessor(0));
        continue;
      }
      if (auto *b = dyn_cast<CondBrInst>(i)) {
        auto *cond = b->getCondition();
        auto *known = s.read(cond).constant();
        auto assume = [&](State &state, bool edge) {
          auto *cmp = dyn_cast<ICmpInst>(cond);
          if (!cmp || !cmp->getOperand(0)->getType()->isIntegerTy())
            return true;
          auto pred = edge ? cmp->getPredicate() : cmp->getInversePredicate();
          if (auto *c = state.read(cmp->getOperand(1)).constant())
            return state.assume(cmp->getOperand(0), c, pred);
          if (auto *c = state.read(cmp->getOperand(0)).constant())
            return state.assume(cmp->getOperand(1), c,
                                ICmpInst::getSwappedPredicate(pred));
          return true;
        };
        if (!known) {
          if (!affordable(s, 1))
            return false;
          auto &other = pending.emplace_back(s, edges.size(), b->getSuccessor(1)).state;
          if (!assume(other, false))
            pending.pop_back();
        }
        bool edge = !known || !known->isZero();
        if (!known && !assume(s, edge))
          break;
        take(b->getSuccessor(!edge));
        continue;
      }
      if (auto *sw = dyn_cast<SwitchInst>(i)) {
        auto *v = sw->getCondition();
        if (auto *c = s.read(v).constant())
          take(sw->findCaseValue(c)->getCaseSuccessor());
        else {
          // Charge the scan even when few cases are possible. Only feasible
          // alternatives need a copy of the caller stack, and cases that
          // share a successor can still imply different input values.
          if (sw->getNumCases() > MaxSteps - steps)
            return false;
          steps += sw->getNumCases();
          Fact source = s.read(v);
          auto range = source.range(v->getType()->getIntegerBitWidth());
          SmallVector<std::pair<ConstantInt *, BasicBlock *>, 8> cases;
          for (auto item : sw->cases()) {
            if (!range.contains(item.getCaseValue()->getValue()))
              continue;
            if (pending.size() + deferred.size() + cases.size() >= MaxPending)
              return false;
            cases.emplace_back(item.getCaseValue(), item.getCaseSuccessor());
          }
          if (!affordable(s, cases.size()))
            return false;
          for (auto [value, dest] : cases) {
            auto &other = pending.emplace_back(s, edges.size(), dest).state;
            other.propagate(v, source, ConstantRange(value->getValue()));
          }
          // Apply exclusions in case order. Only the final default
          // range needs to reach equivalent copies in saved frames.
          if (!cases.empty() && isa<Instruction, Argument>(v)) {
            for (auto [value, dest] : cases)
              range = range.intersectWith(ConstantRange::makeAllowedICmpRegion(
                  ICmpInst::ICMP_NE, ConstantRange(value->getValue())));
            if (!s.propagate(v, source, range))
              break;
          }
          take(sw->getDefaultDest());
        }
        continue;
      }
      if (auto *r = dyn_cast<ReturnInst>(i)) {
        if (s.stack.empty())
          break;
        s.resume(r->getFunction(), r->getReturnValue() ? s.read(r->getReturnValue()) : Fact{});
        continue;
      }
      if (auto *call = dyn_cast<CallInst>(i)) {
        auto *f = call->getCalledFunction();
        if (f && (ir::libraryName(*f) == "reach_error" ||
                  ir::libraryName(*f) == "__vereda_error_label")) {
          if (s.log) {
            log.recover(s.history, s.visits, path);
            // Keep input replay available even when a long route fills
            // the optional storage. Only compare against a complete path.
            if (trackEdges && edges.size() < MaxSavedFacts)
              path.edges = std::move(edges);
          }
          if (proposals && abstracted)
            propose(seen, m, *proposals);
          return false;
        }
        if (!f || call->hasOperandBundles() || f->getName().starts_with("llvm.") ||
            f->getMetadata("vereda.linked.model"))
          return false;
        if (f->isDeclaration()) {
          if ((f->getName() == "exit" && call->arg_size() == 1) ||
              (f->getName() == "abort" && call->arg_empty()))
            break;
          if (!f->getName().starts_with("__VERIFIER_nondet_") || !call->arg_empty() ||
              !call->getType()->isIntegerTy())
            return false;
          s.fresh(call);
        } else {
          // The walker can substitute builtin semantics regardless of
          // whether the input module supplies a definition.
          if (f->getName().starts_with("__VERIFIER_") || f->getName().starts_with("__vereda_") ||
              f->getName().starts_with("__ubsan_") || f->getName().starts_with("pthread_"))
            return false;
          Values args;
          for (Argument &a : f->args())
            args[&a] = s.read(call->getArgOperand(a.getArgNo()));
          liveness.project(s.locals, call->getNextNode());
          if (!s.suspend(call, f))
            return false;
          s.locals = std::move(args);
          scan(f);
          s.pc = &f->getEntryBlock().front();
          if (auto *dest = dispatch[f].select(s, steps)) {
            // The edge prefix is no longer complete. Keep the input
            // history for replay by the ordinary walker on the original IR.
            trackEdges = false;
            s.pc = &dest->front();
          }
          continue;
        }
      } else if (auto *load = dyn_cast<LoadInst>(i)) {
        auto *g = dyn_cast<GlobalVariable>(load->getPointerOperand());
        if (!load->isSimple() || !scalar(g, load->getType()))
          return false;
        s.locals[i] = s.globals.lookup(g);
      } else if (auto *store = dyn_cast<StoreInst>(i)) {
        auto *g = dyn_cast<GlobalVariable>(store->getPointerOperand());
        auto *v = store->getValueOperand();
        if (!store->isSimple() || !scalar(g, v->getType()))
          return false;
        s.globals[g] = s.read(v);
      } else if (auto *cmp = dyn_cast<ICmpInst>(i)) {
        auto a = s.read(cmp->getOperand(0)), b = s.read(cmp->getOperand(1));
        if (cmp->getOperand(0)->getType()->isIntegerTy()) {
          auto bits = width(cmp->getOperand(0));
          auto d = delta(a, b);
          s.locals[i] =
              Fact::from(m.getContext(), numerical::evalICmp(cmp->getPredicate(), a.range(bits),
                                                             b.range(bits), d ? &*d : nullptr));
        } else
          s.locals[i] = {};
      } else if (auto *freeze = dyn_cast<FreezeInst>(i); freeze && i->getType()->isIntegerTy()) {
        // Match the encoder's total bit-vector arithmetic. Undef and
        // poison literals read as unknown, so freezing them stays unknown.
        s.locals[i] = s.read(freeze->getOperand(0));
      } else if (isa<BinaryOperator, CastInst, SelectInst>(i) && i->getType()->isIntegerTy()) {
        auto operand = [&](unsigned n) {
          auto *v = i->getOperand(n);
          return s.read(v).range(width(v));
        };
        Fact result;
        if (auto *bin = dyn_cast<BinaryOperator>(i)) {
          result = Fact::from(m.getContext(),
                              numerical::evalBinary(bin->getOpcode(), operand(0), operand(1)));
          auto a = s.read(i->getOperand(0)), b = s.read(i->getOperand(1));
          if (a.constant() && bin->getOpcode() == Instruction::Add)
            std::swap(a, b);
          if (a.input && b.constant() && !result.constant() &&
              (bin->getOpcode() == Instruction::Add || bin->getOpcode() == Instruction::Sub)) {
            result.input = a.input;
            result.offset = ConstantInt::get(
                m.getContext(), a.offset->getValue() + (bin->getOpcode() == Instruction::Add
                                                            ? b.offset->getValue()
                                                            : -b.offset->getValue()));
          }
        } else if (auto *cast = dyn_cast<CastInst>(i)) {
          if (cast->getSrcTy()->isIntegerTy())
            result = Fact::from(m.getContext(),
                                numerical::evalCast(cast->getOpcode(), operand(0), width(i)));
        } else
          result =
              Fact::from(m.getContext(), numerical::evalSelect(operand(0), operand(1), operand(2)));
        s.locals[i] = result;
      } else
        return false;
      s.pc = i->getNextNode();
    }
  }
  return !seen.empty();
}
} // namespace

bool stateClosure(Function &entry, std::vector<Candidate> &proposals, ClosurePath &path) {
  bool abstracted = false;
  if (explore(entry, &proposals, abstracted, path))
    return true;
  // An arithmetic update can still describe a small finite cycle. If
  // joining those states lost a proof, retain the exact search as fallback.
  return abstracted && explore(entry, nullptr, abstracted, path);
}
} // namespace vereda::analysis
