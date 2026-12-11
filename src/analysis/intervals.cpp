#include "analysis/intervals.h"
#include "ir/callee.h"
#include <climits>
#include <llvm/ADT/DenseMap.h>
#include <llvm/ADT/DenseSet.h>
#include <llvm/ADT/PostOrderIterator.h>
#include <llvm/ADT/SCCIterator.h>
#include <llvm/ADT/SmallPtrSet.h>
#include <llvm/IR/CFG.h>
#include <llvm/IR/IntrinsicInst.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/PatternMatch.h>
#include <memory>

using namespace llvm;
using namespace llvm::PatternMatch;

namespace vereda::analysis {
namespace {

// Ranges a block's path conditions narrowed, valid where the block starts
// or ends. A value without an entry has the range it was defined with.
using Env = DenseMap<const Value *, ConstantRange>;

// Values the function compares with, and their neighbours, by the call
// inlined code came from (null for the function's own) and width, in signed
// order: a widened bound stops at the next one. A loop inlined at many calls
// thus widens with its own copy's constants, as in the callee, instead of
// climbing through every copy's one pass at a time.
using Thresholds = DenseMap<std::pair<const DILocation *, unsigned>, std::vector<APInt>>;

const DILocation *inlinedAt(const Instruction &i) {
  return i.getDebugLoc() ? i.getDebugLoc()->getInlinedAt() : nullptr;
}

// Moves a bound that grew to the next threshold, or else to its signed
// extreme, so that a header's ranges change only a few times. The result
// contains both ranges. The thresholds are those of the code inlined at at
// (or the function's own) of that width, and cell's, both sorted.
ConstantRange widen(const ConstantRange &old, const ConstantRange &now, const Thresholds &marks,
                    const DILocation *at, ArrayRef<APInt> cell) {
  if (old.contains(now))
    return old;
  unsigned w = old.getBitWidth();
  APInt lo = old.getSignedMin(), hi = old.getSignedMax();
  ArrayRef<APInt> sorted;
  if (auto it = marks.find({at, w}); it != marks.end())
    sorted = it->second;
  if (APInt m = now.getSignedMin(); m.slt(lo)) {
    lo = APInt::getSignedMinValue(w);
    for (ArrayRef<APInt> ts : {sorted, cell})
      for (const APInt &t : ts)
        if (t.sle(m) && t.sgt(lo))
          lo = t;
  }
  if (APInt m = now.getSignedMax(); m.sgt(hi)) {
    hi = APInt::getSignedMaxValue(w);
    for (ArrayRef<APInt> ts : {sorted, cell})
      for (const APInt &t : reverse(ts))
        if (t.sge(m) && t.slt(hi))
          hi = t;
  }
  return ConstantRange::getNonEmpty(lo, hi + 1);
}

// The constants an instruction compares or switches with.
SmallVector<const APInt *, 4> compared(const User *u) {
  SmallVector<const APInt *, 4> cs;
  if (auto *cmp = dyn_cast<ICmpInst>(u))
    for (const Value *v : cmp->operands())
      if (auto *c = dyn_cast<ConstantInt>(v))
        cs.push_back(&c->getValue());
  if (auto *sw = dyn_cast<SwitchInst>(u))
    for (auto c : sw->cases())
      cs.push_back(&c.getCaseValue()->getValue());
  return cs;
}

void sortUnique(std::vector<APInt> &ts) {
  sort(ts, [](const APInt &a, const APInt &b) { return a.slt(b); });
  ts.erase(std::unique(ts.begin(), ts.end()), ts.end());
}

// One input and one last result per function. Growing inputs are joined,
// then widened; summaries cover every call site that has reached the function.
struct FunctionState {
  Env input, returned;
  std::vector<Candidate> candidates;
  Thresholds thresholds;
  unsigned growths = 0;
  bool ready = false;
  bool initialized = false;
  bool returns = false;
};

class Program {
public:
  explicit Program(const Module &module) {
    // Only whole scalar cells whose addresses never escape are tracked.
    // Unsupported uses leave a cell permanently unknown.
    for (const GlobalVariable &g : module.globals()) {
      if (!g.getValueType()->isIntegerTy())
        continue;
      bool scalar = true;
      for (const User *u : g.users()) {
        if (auto *load = dyn_cast<LoadInst>(u)) {
          scalar &= load->getPointerOperand() == &g && load->getType() == g.getValueType() &&
                    load->isSimple();
        } else if (auto *store = dyn_cast<StoreInst>(u)) {
          scalar &= store->getPointerOperand() == &g &&
                    store->getValueOperand()->getType() == g.getValueType() && store->isSimple();
        } else {
          scalar = false;
        }
      }
      if (!scalar)
        continue;
      globals.push_back(&g);
      // The constants the program orders the cell against, and their
      // neighbours: the function that loops over a cell, or passes it on,
      // need not be the one that bounds it. Equality and switch cases are
      // omitted here: finite-state dispatch tables test a cell against every
      // mode constant without bounding a numeric range, and tightening those
      // discrete-state intervals adds harder candidate hypotheses to the
      // inductive step without helping the proof.
      std::vector<APInt> &ts = cells[&g];
      for (const User *access : g.users())
        for (const User *u : access->users())
          if (auto *cmp = dyn_cast<ICmpInst>(u); cmp && !cmp->isEquality())
            for (const APInt *c : compared(u))
              for (APInt t : {*c - 1, *c, *c + 1})
                ts.push_back(t);
      sortUnique(ts);
    }
  }

  ArrayRef<APInt> cell(const Value *v) const {
    auto it = cells.find(v);
    return it == cells.end() ? ArrayRef<APInt>() : ArrayRef<APInt>(it->second);
  }

  const FunctionState &analyse(const Function &f, Env seed);

  SmallPtrSet<const Function *, 16> active;
  bool recursive = false;
  bool changed = false;
  SmallVector<const GlobalVariable *, 4> globals;
  DenseMap<const Value *, std::vector<APInt>> cells;
  DenseMap<const Function *, std::unique_ptr<FunctionState>> functions;
};

Thresholds thresholds(const Function &f) {
  Thresholds thresholds;
  for (const BasicBlock *b : ReversePostOrderTraversal<const Function *>(&f))
    for (const Instruction &i : *b)
      for (const APInt *c : compared(&i))
        for (APInt t : {*c - 1, *c, *c + 1})
          thresholds[{inlinedAt(i), c->getBitWidth()}].push_back(t);
  for (auto &[w, ts] : thresholds)
    sortUnique(ts);
  return thresholds;
}

class Intervals {
public:
  explicit Intervals(const Function &f, Env seed, Program &program,
                     const Thresholds &thresholds)
      : program(program), entry(&f.getEntryBlock()), thresholds(thresholds),
        globals(program.globals), initial(std::move(seed)) {
    for (const BasicBlock *b : ReversePostOrderTraversal<const Function *>(&f)) {
      position[b] = order.size();
      order.push_back(b);
    }
    // A block entered by a retreating edge heads a loop; every cycle has
    // one, so widening there ends the ascent.
    for (const BasicBlock *b : order)
      for (const BasicBlock *p : predecessors(b))
        if (auto it = position.find(p); it != position.end() && it->second >= position[b])
          headers.insert(b);
    // Strongly connected components come sinks first, so no path leads
    // from a block to one of a higher rank.
    unsigned n = 0;
    for (auto it = scc_begin(&f); !it.isAtEnd(); ++it, ++n)
      for (const BasicBlock *b : *it)
        rank[b] = n;
    while (pass(true))
      ;
    // Two descending passes recover bounds the widening lost, such as a
    // counter's exit test.
    pass(false);
    pass(false);
  }

  std::vector<Candidate> results() const {
    std::vector<Candidate> out;
    for (const BasicBlock *b : order) {
      if (!headers.contains(b))
        continue;
      if (auto state = in.find(b); state != in.end())
        for (const GlobalVariable *g : globals)
          if (auto it = state->second.find(g); it != state->second.end() &&
              !it->second.isFullSet() && !it->second.isEmptySet())
            out.push_back({b, {{g, APInt(it->second.getBitWidth(), 1)}}, {it->second}});
      for (const PHINode &phi : b->phis())
        if (auto it = values.find(&phi); it != values.end() && !it->second.isFullSet() &&
                                         !it->second.isEmptySet())
          out.push_back({b, {{&phi, APInt(it->second.getBitWidth(), 1)}}, {it->second}});
    }
    return out;
  }

  bool canReturn() const {
    return any_of(order, [&](const BasicBlock *b) {
      return isa<ReturnInst>(b->getTerminator()) && out.contains(b);
    });
  }

  // Return blocks join both cells and an integer result. A function key
  // names the result only in this temporary return environment.
  Env returns() const {
    Env joined;
    bool first = true;
    for (const BasicBlock *b : order)
      if (auto *ret = dyn_cast<ReturnInst>(b->getTerminator()))
        if (auto it = out.find(b); it != out.end()) {
          Env state;
          for (const GlobalVariable *g : globals)
            state.insert_or_assign(g, get(it->second, g));
          if (const Value *v = ret->getReturnValue(); v && v->getType()->isIntegerTy())
            state.insert_or_assign(entry->getParent(), get(it->second, v));
          for (auto &[v, r] : state) {
            auto old = joined.find(v);
            joined.insert_or_assign(v, first ? r : old->second.unionWith(r));
          }
          first = false;
        }
    return joined;
  }

private:
  Program &program;
  const BasicBlock *entry;
  std::vector<const BasicBlock *> order;
  DenseMap<const BasicBlock *, unsigned> position;
  DenseSet<const BasicBlock *> headers;
  const Thresholds &thresholds;
  const SmallVector<const GlobalVariable *, 4> &globals;
  Env initial;
  // Each integer instruction's range as last computed, phis included.
  DenseMap<const Value *, ConstantRange> values;
  // Where a header starts and a block ends; a block without an end is not
  // reached. Only a header's start is read again, to widen or narrow it.
  DenseMap<const BasicBlock *, Env> in, out;
  DenseMap<const BasicBlock *, unsigned> rank;
  DenseMap<const Value *, unsigned> readRanks;

  // The lowest rank of a block that may read v's entry: its own (a load
  // narrows itself), its users', and, for the comparisons, casts and
  // boolean operators that assume() and the assume calls look through,
  // their users'.
  unsigned readRank(const Value *v) {
    if (auto it = readRanks.find(v); it != readRanks.end())
      return it->second;
    readRanks[v] = UINT_MAX;
    unsigned low = UINT_MAX;
    if (auto *i = dyn_cast<Instruction>(v))
      if (auto at = rank.find(i->getParent()); at != rank.end())
        low = at->second;
    for (const User *u : v->users()) {
      auto *i = dyn_cast<Instruction>(u);
      auto at = i ? rank.find(i->getParent()) : rank.end();
      if (at == rank.end())
        continue;
      low = std::min(low, at->second);
      if (isa<ICmpInst, ZExtInst>(i) ||
          (i->getType()->isIntegerTy(1) && isa<BinaryOperator, SelectInst>(i)))
        low = std::min(low, readRank(i));
    }
    return readRanks[v] = low;
  }

  // Drops the entries no block reachable from b reads: otherwise a function
  // of many loops in a row, as inlining several calls makes, carries every
  // exit test it narrowed to its end, and each block copies them all.
  void prune(Env &e, const BasicBlock *b) {
    unsigned at = rank.lookup(b);
    e.remove_if([&](const auto &item) {
      return !isa<GlobalVariable>(item.first) && readRank(item.first) > at;
    });
  }

  ConstantRange get(const Env &e, const Value *v) const {
    if (auto *c = dyn_cast<ConstantInt>(v))
      return ConstantRange(c->getValue());
    if (auto it = e.find(v); it != e.end())
      return it->second;
    if (auto it = values.find(v); it != values.end())
      return it->second;
    Type *type = isa<GlobalVariable>(v) ? cast<GlobalVariable>(v)->getValueType() : v->getType();
    return ConstantRange::getFull(type->getIntegerBitWidth());
  }

  static bool tracked(const Value *v) {
    return v->getType()->isIntegerTy() && isa<Instruction, Argument>(v);
  }

  // Narrows e to the paths where cond equals holds; false where no path
  // can take that value.
  bool assume(Env &e, const Value *cond, bool holds) {
    ConstantRange c = get(e, cond);
    if (const APInt *known = c.getSingleElement())
      return known->isOne() == holds;
    if (tracked(cond))
      e.insert_or_assign(cond, ConstantRange(APInt(1, holds)));
    const Value *x, *y;
    if (match(cond, m_Not(m_Value(x))))
      return assume(e, x, !holds);
    if (holds ? match(cond, m_LogicalAnd(m_Value(x), m_Value(y)))
              : match(cond, m_LogicalOr(m_Value(x), m_Value(y))))
      return assume(e, x, holds) && assume(e, y, holds);
    auto *cmp = dyn_cast<ICmpInst>(cond);
    if (!cmp || !cmp->getOperand(0)->getType()->isIntegerTy())
      return true;
    CmpInst::Predicate pred = holds ? cmp->getPredicate() : cmp->getInversePredicate();
    const Value *a = cmp->getOperand(0), *b = cmp->getOperand(1);
    ConstantRange ra = get(e, a), rb = get(e, b);
    ConstantRange na = ra.intersectWith(ConstantRange::makeAllowedICmpRegion(pred, rb));
    ConstantRange nb = rb.intersectWith(
        ConstantRange::makeAllowedICmpRegion(CmpInst::getSwappedPredicate(pred), ra));
    if (na.isEmptySet() || nb.isEmptySet())
      return false;
    if (tracked(a))
      e.insert_or_assign(a, na);
    if (tracked(b))
      e.insert_or_assign(b, nb);
    return true;
  }

  // The state on the edge from p to b, or false if the edge cannot be taken.
  bool edge(const BasicBlock *p, const BasicBlock *b, Env &e) {
    auto it = out.find(p);
    if (it == out.end())
      return false;
    e = it->second;
    const Instruction *term = p->getTerminator();
    if (auto *br = dyn_cast<CondBrInst>(term); br && br->getSuccessor(0) != br->getSuccessor(1))
      if (!assume(e, br->getCondition(), br->getSuccessor(0) == b))
        return false;
    if (auto *sw = dyn_cast<SwitchInst>(term); sw && sw->getDefaultDest() != b) {
      const Value *v = sw->getCondition();
      ConstantRange cases = ConstantRange::getEmpty(v->getType()->getIntegerBitWidth());
      for (auto c : sw->cases())
        if (c.getCaseSuccessor() == b)
          cases = cases.unionWith(ConstantRange(c.getCaseValue()->getValue()));
      ConstantRange r = get(e, v).intersectWith(cases);
      if (r.isEmptySet())
        return false;
      if (tracked(v))
        e.insert_or_assign(v, r);
    }
    // A branch's constraint on a load also constrains its cell if nothing
    // could have written memory since that load. Later blocks then reload
    // the narrowed range, as a counter's increment does after its exit test.
    for (const Instruction &i : *p)
      if (auto *load = dyn_cast<LoadInst>(&i))
        if (auto *g = dyn_cast<GlobalVariable>(load->getPointerOperand());
            g && is_contained(globals, g) &&
            none_of(make_range(std::next(load->getIterator()), p->end()),
                    [](const Instruction &after) { return after.mayWriteToMemory(); }))
          e.insert_or_assign(g, get(e, g).intersectWith(get(e, load)));
    return true;
  }

  ConstantRange transfer(const Env &e, const Instruction &i) const {
    unsigned w = i.getType()->getIntegerBitWidth();
    auto integer = [](const Value *v) { return v->getType()->isIntegerTy(); };
    if (auto *load = dyn_cast<LoadInst>(&i))
      if (auto *g = dyn_cast<GlobalVariable>(load->getPointerOperand());
          g && is_contained(globals, g))
        return get(e, g);
    if (auto *bo = dyn_cast<BinaryOperator>(&i))
      return get(e, bo->getOperand(0)).binaryOp(bo->getOpcode(), get(e, bo->getOperand(1)));
    if (auto *c = dyn_cast<CastInst>(&i); c && integer(c->getOperand(0)))
      return get(e, c->getOperand(0)).castOp(c->getOpcode(), w);
    if (auto *cmp = dyn_cast<ICmpInst>(&i); cmp && integer(cmp->getOperand(0))) {
      ConstantRange a = get(e, cmp->getOperand(0)), b = get(e, cmp->getOperand(1));
      if (a.icmp(cmp->getPredicate(), b))
        return ConstantRange(APInt(1, 1));
      if (a.icmp(cmp->getInversePredicate(), b))
        return ConstantRange(APInt(1, 0));
      return ConstantRange::getFull(1);
    }
    if (auto *s = dyn_cast<SelectInst>(&i); s && integer(s->getCondition())) {
      ConstantRange c = get(e, s->getCondition());
      if (const APInt *known = c.getSingleElement())
        return get(e, known->isOne() ? s->getTrueValue() : s->getFalseValue());
      return get(e, s->getTrueValue()).unionWith(get(e, s->getFalseValue()));
    }
    if (auto *fr = dyn_cast<FreezeInst>(&i); fr && !isa<UndefValue>(fr->getOperand(0)))
      return get(e, fr->getOperand(0));
    if (auto *ii = dyn_cast<IntrinsicInst>(&i);
        ii && ConstantRange::isIntrinsicSupported(ii->getIntrinsicID())) {
      SmallVector<ConstantRange, 2> ops;
      for (const Value *arg : ii->args()) {
        if (!integer(arg))
          return ConstantRange::getFull(w);
        ops.push_back(get(e, arg));
      }
      return ConstantRange::intrinsic(ii->getIntrinsicID(), ops);
    }
    return ConstantRange::getFull(w);
  }

  // At a header, the new range widens the last (ascending) or narrows it.
  ConstantRange update(const Value *v, const ConstantRange *old, const ConstantRange &now,
                       const BasicBlock *header, bool ascending) const {
    if (!header || !old)
      return now;
    return ascending ? widen(*old, now, thresholds, inlinedAt(*header->getTerminator()),
                             program.cell(v))
                     : old->intersectWith(now);
  }

  bool set(const Value *v, const ConstantRange &r) {
    auto [it, fresh] = values.try_emplace(v, r);
    if (fresh)
      return true;
    if (it->second == r)
      return false;
    it->second = r;
    return true;
  }

  // One pass over the blocks in reverse post order; true if anything changed.
  bool pass(bool ascending) {
    bool changed = false;
    for (const BasicBlock *b : order) {
      bool header = headers.contains(b);
      SmallVector<std::pair<const BasicBlock *, Env>, 2> edges;
      SmallPtrSet<const BasicBlock *, 4> seen;
      for (const BasicBlock *p : predecessors(b))
        if (seen.insert(p).second)
          if (Env e; edge(p, b, e))
            edges.emplace_back(p, std::move(e));
      // A block once reached keeps its last state while ascending, so that
      // the ascent only grows; descending, it is dropped.
      if (edges.empty() && b != entry) {
        if (!ascending)
          changed |= out.erase(b);
        continue;
      }
      // Keep what every edge narrowed, joined.
      Env e = b == entry ? initial : Env{};
      if (!edges.empty())
        for (auto &[v, r] : edges[0].second) {
          ConstantRange joined = r;
          for (auto &[p, pe] : drop_begin(edges)) {
            auto other = pe.find(v);
            if (other == pe.end()) {
              joined = ConstantRange::getFull(r.getBitWidth());
              break;
            }
            joined = joined.unionWith(other->second);
          }
          if (!joined.isFullSet() || isa<GlobalVariable>(v))
            e.insert_or_assign(v, joined);
        }
      for (const PHINode &phi : b->phis())
        e.erase(&phi);
      if (header)
        if (auto old = in.find(b); old != in.end())
          for (auto &[v, r] : e)
            if (auto was = old->second.find(v); was != old->second.end())
              r = update(v, &was->second, r, b, ascending);
      if (header)
        in.insert_or_assign(b, e);
      for (const PHINode &phi : b->phis()) {
        if (!phi.getType()->isIntegerTy())
          continue;
        ConstantRange r = ConstantRange::getEmpty(phi.getType()->getIntegerBitWidth());
        for (auto &[p, pe] : edges)
          r = r.unionWith(get(pe, phi.getIncomingValueForBlock(p)));
        auto old = values.find(&phi);
        changed |= set(&phi, update(&phi, old == values.end() ? nullptr : &old->second, r,
                                    header ? b : nullptr, ascending));
      }
      bool reached = true;
      for (const Instruction &i : make_range(b->getFirstNonPHIIt(), b->end())) {
        if (auto *store = dyn_cast<StoreInst>(&i))
          if (auto *g = dyn_cast<GlobalVariable>(store->getPointerOperand());
              g && is_contained(globals, g))
            e.insert_or_assign(g, get(e, store->getValueOperand()));
        bool followed = false;
        if (auto *call = dyn_cast<CallBase>(&i)) {
          // This activation computes a fresh result, even if an earlier
          // iteration narrowed the same call instruction on a branch.
          e.erase(&i);
          const Function *callee = ir::calledFunction(*call);
          if (callee && !callee->isDeclaration()) {
            Env seed;
            for (const GlobalVariable *g : globals)
              seed.insert_or_assign(g, get(e, g));
            for (const Argument &arg : callee->args())
              if (arg.getType()->isIntegerTy()) {
                const Value *actual = ir::calledArgument(*call, arg);
                seed.insert_or_assign(&arg, actual ? get(e, actual)
                    : ConstantRange::getFull(arg.getType()->getIntegerBitWidth()));
              }
            const FunctionState &summary = program.analyse(*callee, std::move(seed));
            if (!summary.returns) {
              reached = false;
              break;
            }
            const Env &returned = summary.returned;
            for (const GlobalVariable *g : globals) {
              auto r = returned.find(g);
              e.insert_or_assign(g, r == returned.end()
                  ? ConstantRange::getFull(g->getValueType()->getIntegerBitWidth()) : r->second);
            }
            if (i.getType()->isIntegerTy()) {
              auto r = i.getType() == callee->getReturnType()
                  ? returned.find(callee) : returned.end();
              changed |= set(&i, r == returned.end()
                  ? ConstantRange::getFull(i.getType()->getIntegerBitWidth()) : r->second);
            }
            followed = true;
          } else {
            bool builtin = callee && callee->isDeclaration() &&
                (callee->getName().starts_with("__VERIFIER_nondet_") ||
                 callee->getName() == "__VERIFIER_assume" ||
                 callee->getName() == "__VERIFIER_assert");
            if (!builtin && call->mayWriteToMemory() && !call->onlyAccessesArgMemory())
              for (const GlobalVariable *g : globals)
                e.insert_or_assign(g, ConstantRange::getFull(g->getValueType()->getIntegerBitWidth()));
          }
        }
        // A new load must not reuse a previous iteration's path constraint.
        if (isa<LoadInst>(i))
          e.erase(&i);
        if (i.getType()->isIntegerTy() && !followed)
          changed |= set(&i, transfer(e, i));
        // Past an assume or an assert, its condition holds.
        if (auto *call = dyn_cast<CallInst>(&i); call && call->arg_size() == 1) {
          const Function *callee = ir::calledFunction(*call);
          const Value *c = call->getArgOperand(0);
          if (!callee || !(callee->getName() == "__VERIFIER_assume" ||
                           callee->getName() == "__VERIFIER_assert"))
            continue;
          match(c, m_ZExt(m_Value(c)));
          if (c->getType()->isIntegerTy(1)) {
            reached = assume(e, c, true);
          } else if (c->getType()->isIntegerTy()) {
            ConstantRange nonzero = ConstantRange(APInt::getZero(c->getType()->getIntegerBitWidth()))
                                        .inverse()
                                        .intersectWith(get(e, c));
            reached = !nonzero.isEmptySet();
            if (reached && tracked(c))
              e.insert_or_assign(c, nonzero);
          }
          if (!reached)
            break;
        }
      }
      if (!reached) {
        if (!ascending)
          changed |= out.erase(b);
        continue;
      }
      prune(e, b);
      if (auto it = out.find(b); it == out.end()) {
        out.try_emplace(b, std::move(e));
        changed = true;
      } else if (!(it->second == e)) {
        it->second = std::move(e);
        changed = true;
      }
    }
    return changed;
  }
};

const FunctionState &Program::analyse(const Function &f, Env seed) {
  for (const GlobalVariable *g : globals)
    seed.try_emplace(g, ConstantRange::getFull(g->getValueType()->getIntegerBitWidth()));
  for (const Argument &arg : f.args())
    if (arg.getType()->isIntegerTy())
      seed.try_emplace(&arg, ConstantRange::getFull(arg.getType()->getIntegerBitWidth()));
  auto &slot = functions[&f];
  if (!slot) {
    slot = std::make_unique<FunctionState>();
    slot->thresholds = thresholds(f);
  }
  FunctionState &state = *slot;
  bool covered = state.initialized && all_of(seed, [&](const auto &item) {
    return state.input.find(item.first)->second.contains(item.second);
  });
  if (state.ready && covered)
    return state;
  if (!state.initialized) {
    state.initialized = true;
    state.input = std::move(seed);
    changed = true;
  } else if (!covered) {
    // Two joins keep nearby entry constants precise. Subsequent growth uses
    // the same finite threshold widening as headers, so inputs converge.
    bool widening = state.growths == 2;
    if (!widening)
      ++state.growths;
    for (const auto &[v, r] : seed) {
      auto old = state.input.find(v);
      ConstantRange joined = old->second.unionWith(r);
      ConstantRange next =
          widening ? widen(old->second, joined, state.thresholds, nullptr, cell(v)) : joined;
      changed |= next != old->second;
      old->second = next;
    }
  }
  if (active.contains(&f)) {
    recursive = true;
    return state;
  }
  state.ready = false;
  active.insert(&f);
  Intervals run(f, state.input, *this, state.thresholds);
  active.erase(&f);
  Env returned = run.returns();
  if (recursive) {
    // Summary ranges only ascend. Widening bounds recursive cycles even when
    // calls inside a loop repeatedly grow a callee's input or return values.
    for (auto &[v, r] : returned)
      if (auto old = state.returned.find(v); old != state.returned.end())
        r = widen(old->second, old->second.unionWith(r), state.thresholds, nullptr, cell(v));
    if (!run.canReturn())
      returned = state.returned;
  }
  changed |= state.returned != returned || (!state.returns && run.canReturn());
  state.returned = std::move(returned);
  state.returns |= run.canReturn();
  state.candidates = run.results();
  state.ready = true;
  return state;
}

} // namespace

std::vector<Candidate> intervalCandidates(const Function &f) {
  if (f.isDeclaration())
    return {};
  Program program(*f.getParent());
  Env seed;
  for (const GlobalVariable *g : program.globals)
    if (g->hasInitializer())
      if (auto *c = dyn_cast<ConstantInt>(g->getInitializer()))
        seed.try_emplace(g, ConstantRange(c->getValue()));
  program.analyse(f, seed);
  // Revisit callers after recursive summaries grow. Each round keeps joined
  // inputs and widened returns, starting unseen recursive returns at bottom.
  while (program.recursive && program.changed) {
    program.changed = false;
    for (auto &[g, state] : program.functions)
      state->ready = false;
    program.analyse(f, seed);
  }
  std::vector<Candidate> out;
  // Module order, not the map's pointer order, keeps the output deterministic.
  for (const Function &g : *f.getParent())
    if (auto it = program.functions.find(&g); it != program.functions.end())
      append_range(out, it->second->candidates);
  return out;
}

} // namespace vereda::analysis
