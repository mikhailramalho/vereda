#include "analysis/intervals.h"
#include <llvm/ADT/DenseMap.h>
#include <llvm/ADT/DenseSet.h>
#include <llvm/ADT/PostOrderIterator.h>
#include <llvm/IR/CFG.h>
#include <llvm/IR/IntrinsicInst.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/PatternMatch.h>

using namespace llvm;
using namespace llvm::PatternMatch;

namespace vereda::analysis {
namespace {

// Ranges a block's path conditions narrowed, valid where the block starts
// or ends. A value without an entry has the range it was defined with.
using Env = DenseMap<const Value *, ConstantRange>;

// Values the function compares with, and their neighbours, by width and in
// signed order: a widened bound stops at the next one.
using Thresholds = DenseMap<unsigned, std::vector<APInt>>;

// Moves a bound that grew to the next threshold, or else to its signed
// extreme, so that a header's ranges change only a few times. The result
// contains both ranges.
ConstantRange widen(const ConstantRange &old, const ConstantRange &now, const Thresholds &marks) {
  if (old.contains(now))
    return old;
  unsigned w = old.getBitWidth();
  APInt lo = old.getSignedMin(), hi = old.getSignedMax();
  ArrayRef<APInt> sorted;
  if (auto it = marks.find(w); it != marks.end())
    sorted = it->second;
  if (APInt m = now.getSignedMin(); m.slt(lo)) {
    lo = APInt::getSignedMinValue(w);
    for (const APInt &t : sorted)
      if (t.sle(m))
        lo = t;
  }
  if (APInt m = now.getSignedMax(); m.sgt(hi)) {
    hi = APInt::getSignedMaxValue(w);
    for (const APInt &t : reverse(sorted))
      if (t.sge(m))
        hi = t;
  }
  return ConstantRange::getNonEmpty(lo, hi + 1);
}

class Intervals {
public:
  explicit Intervals(const Function &f) : entry(&f.getEntryBlock()) {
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
    for (const BasicBlock *b : order)
      for (const Instruction &i : *b) {
        SmallVector<const APInt *, 4> cs;
        if (auto *cmp = dyn_cast<ICmpInst>(&i))
          for (const Value *v : cmp->operands())
            if (auto *c = dyn_cast<ConstantInt>(v))
              cs.push_back(&c->getValue());
        if (auto *sw = dyn_cast<SwitchInst>(&i))
          for (auto c : sw->cases())
            cs.push_back(&c.getCaseValue()->getValue());
        for (const APInt *c : cs)
          for (APInt t : {*c - 1, *c, *c + 1})
            thresholds[c->getBitWidth()].push_back(t);
      }
    for (auto &[w, ts] : thresholds) {
      sort(ts, [](const APInt &a, const APInt &b) { return a.slt(b); });
      ts.erase(std::unique(ts.begin(), ts.end()), ts.end());
    }
    // Only whole scalar cells whose addresses never escape are tracked.
    // Unsupported uses leave a cell permanently unknown.
    for (const GlobalVariable &g : f.getParent()->globals()) {
      if (!g.getValueType()->isIntegerTy())
        continue;
      bool used = false, scalar = true;
      for (const User *u : g.users()) {
        if (auto *load = dyn_cast<LoadInst>(u)) {
          scalar &= load->getPointerOperand() == &g && load->getType() == g.getValueType() &&
                    load->isSimple();
          used |= load->getFunction() == &f;
        } else if (auto *store = dyn_cast<StoreInst>(u)) {
          scalar &= store->getPointerOperand() == &g &&
                    store->getValueOperand()->getType() == g.getValueType() && store->isSimple();
          used |= store->getFunction() == &f;
        } else {
          scalar = false;
        }
      }
      if (used && scalar)
        globals.push_back(&g);
    }
    for (const GlobalVariable *g : globals)
      initial.try_emplace(g, ConstantRange::getFull(g->getValueType()->getIntegerBitWidth()));
    if (f.getName() == "main")
      for (const GlobalVariable *g : globals)
        if (auto *c = dyn_cast_or_null<ConstantInt>(g->hasInitializer() ? g->getInitializer() : nullptr))
          initial.insert_or_assign(g, ConstantRange(c->getValue()));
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

private:
  const BasicBlock *entry;
  std::vector<const BasicBlock *> order;
  DenseMap<const BasicBlock *, unsigned> position;
  DenseSet<const BasicBlock *> headers;
  Thresholds thresholds;
  SmallVector<const GlobalVariable *, 4> globals;
  Env initial;
  // Each integer instruction's range as last computed, phis included.
  DenseMap<const Value *, ConstantRange> values;
  // Where a block starts and ends; a block without one is not reached.
  DenseMap<const BasicBlock *, Env> in, out;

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
    if (auto *br = dyn_cast<BranchInst>(term);
        br && br->isConditional() && br->getSuccessor(0) != br->getSuccessor(1))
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
  ConstantRange update(const ConstantRange *old, const ConstantRange &now, bool header,
                       bool ascending) const {
    if (!header || !old)
      return now;
    return ascending ? widen(*old, now, thresholds) : old->intersectWith(now);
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
              r = update(&was->second, r, true, ascending);
      in.insert_or_assign(b, e);
      for (const PHINode &phi : b->phis()) {
        if (!phi.getType()->isIntegerTy())
          continue;
        ConstantRange r = ConstantRange::getEmpty(phi.getType()->getIntegerBitWidth());
        for (auto &[p, pe] : edges)
          r = r.unionWith(get(pe, phi.getIncomingValueForBlock(p)));
        auto old = values.find(&phi);
        changed |= set(&phi, update(old == values.end() ? nullptr : &old->second, r, header,
                                    ascending));
      }
      bool reached = true;
      for (const Instruction &i : make_range(b->getFirstNonPHIIt(), b->end())) {
        if (auto *store = dyn_cast<StoreInst>(&i))
          if (auto *g = dyn_cast<GlobalVariable>(store->getPointerOperand());
              g && is_contained(globals, g))
            e.insert_or_assign(g, get(e, store->getValueOperand()));
        // Scalar cells do not escape, but a call can still name a global.
        if (auto *call = dyn_cast<CallBase>(&i); call && call->mayWriteToMemory() &&
                                                   !call->onlyAccessesArgMemory()) {
          const Function *callee = call->getCalledFunction();
          bool builtin = callee && callee->isDeclaration() &&
                         (callee->getName().starts_with("__VERIFIER_nondet_") ||
                          callee->getName() == "__VERIFIER_assume" ||
                          callee->getName() == "__VERIFIER_assert");
          if (!builtin)
            for (const GlobalVariable *g : globals)
              e.insert_or_assign(g, ConstantRange::getFull(g->getValueType()->getIntegerBitWidth()));
        }
        // A new load must not reuse a previous iteration's path constraint.
        if (isa<LoadInst>(i))
          e.erase(&i);
        if (i.getType()->isIntegerTy())
          changed |= set(&i, transfer(e, i));
        // Past an assume or an assert, its condition holds.
        if (auto *call = dyn_cast<CallInst>(&i); call && call->arg_size() == 1) {
          const Function *callee = call->getCalledFunction();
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
      auto [it, fresh] = out.try_emplace(b, e);
      if (!fresh && !(it->second == e)) {
        it->second = std::move(e);
        changed = true;
      }
      changed |= fresh;
    }
    return changed;
  }
};

} // namespace

std::vector<Candidate> intervalCandidates(const Function &f) {
  if (f.isDeclaration())
    return {};
  return Intervals(f).results();
}

} // namespace vereda::analysis
