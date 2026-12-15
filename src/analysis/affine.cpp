#include "analysis/affine.h"
#include "analysis/integer_rows.h"
#include "ir/callee.h"
#include <algorithm>
#include <deque>
#include <llvm/ADT/DenseMap.h>
#include <llvm/ADT/DenseSet.h>
#include <llvm/ADT/STLExtras.h>
#include <llvm/Analysis/LoopInfo.h>
#include <llvm/IR/CFG.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/Dominators.h>
#include <llvm/IR/Instructions.h>
#include <map>
#include <optional>

using namespace llvm;
namespace vereda::analysis {
namespace {
// Karr over unbounded integer lifts, separately for each LLVM width. Add,
// subtract, constant multiply and left shift commute with reduction modulo
// 2^w, so every concrete execution has a lifted execution in this hull. Branch
// guards are ignored; unsupported results get independent integer directions.
// Integer annihilators of the lifted hull therefore hold modulo 2^w too.
// This can miss congruences, but never treats the residue ring as a field.
// Exact arithmetic below represents rational row spaces by primitive integer
// rows. Division normalizes a row; it is never division in the residue ring.
using namespace integer_rows;

using Row = std::vector<APInt>;
Row zero(unsigned n) { return Row(n, APInt(2, 0)); }
unsigned pivot(const Row &r) {
  return llvm::find_if(r, [](const APInt &x) { return !x.isZero(); }) -
         r.begin();
}
void eliminate(Row &a, const Row &b, unsigned p) {
  APInt k = a[p];
  if (k.isZero())
    return;
  for (unsigned j = 0; j < a.size(); ++j)
    a[j] = sum(product(a[j], b[p]), negative(product(b[j], k)));
  primitive(a);
}
// Homogeneous span: points have last coordinate one, directions zero.
// Empty is bottom. Join is the exact rational affine hull, with no widening.
struct Space {
  std::vector<Row> rows;
  bool reduced = true;
  void reduce() {
    if (reduced)
      return;
    auto generators = std::move(rows);
    rows.clear();
    reduced = true;
    for (auto &r : generators)
      insert(std::move(r));
  }
  bool insert(Row r) {
    for (const Row &b : rows)
      eliminate(r, b, pivot(b));
    unsigned p = pivot(r);
    if (p == r.size())
      return false;
    primitive(r);
    if (r[p].isNegative())
      for (auto &x : r)
        x = negative(x);
    for (Row &b : rows)
      eliminate(b, r, p);
    rows.push_back(std::move(r));
    llvm::sort(rows,
               [](const Row &a, const Row &b) { return pivot(a) < pivot(b); });
    return true;
  }
  bool join(const Space &other) {
    reduce();
    bool changed = false;
    for (const Row &r : other.rows)
      changed |= insert(r);
    return changed;
  }
};
struct Hull {
  Loop &loop;
  unsigned width;
  const DenseSet<const Value *> *needed;
  std::vector<const Value *> values;
  DenseMap<const Value *, unsigned> index;
  unsigned headerSize = 0;
  unsigned externalEnd = 0;
  void add(const Value *v) {
    if (!v->getType()->isIntegerTy(width) || isa<Constant>(v) ||
        (needed && !needed->contains(v)) || index.count(v))
      return;
    index[v] = values.size();
    values.push_back(v);
  }
  Hull(Loop &l, unsigned w, const DenseSet<const Value *> *needed)
      : loop(l), width(w), needed(needed) {
    for (auto &p : l.getHeader()->phis())
      add(&p);
    headerSize = values.size();
    // Values defined outside this loop are immutable parameters, independent
    // unless literally identical. No assumption about their ranges is needed.
    for (auto *b : l.blocks())
      for (auto &i : *b)
        for (auto &v : i.operands())
          if (auto *inst = dyn_cast<Instruction>(v); !inst || !l.contains(inst))
            add(v);
    externalEnd = values.size();
    for (auto *b : l.blocks())
      for (auto &i : *b)
        add(&i);
  }
  std::optional<Row> expression(const Value *v) const {
    Row r = zero(values.size() + 1);
    if (auto *c = dyn_cast<ConstantInt>(v)) {
      if (c->getBitWidth() != width)
        return std::nullopt;
      r.back() = compact(c->getValue().sext(width + 1));
    } else {
      auto it = index.find(v);
      if (it == index.end())
        return std::nullopt;
      r[it->second] = APInt(2, 1);
    }
    return r;
  }
  // Apply simultaneous assignments. An absent expression is a fresh free
  // direction, preserving all relations among the other coordinates.
  void assign(Space &s,
              const std::vector<std::pair<unsigned, std::optional<Row>>>
                  &updates) const {
    if (updates.empty() || s.rows.empty())
      return;
    // Evaluate sparse right sides against the old row before writing any
    // coordinate. In particular, edge phis are simultaneous assignments.
    std::vector<std::vector<std::pair<unsigned, APInt>>> expressions;
    for (const auto &[i, e] : updates) {
      auto &terms = expressions.emplace_back();
      if (e)
        for (unsigned j = 0; j < e->size(); ++j)
          if (!(*e)[j].isZero())
            terms.emplace_back(j, (*e)[j]);
    }
    for (Row &r : s.rows) {
      Row results = zero(updates.size());
      for (unsigned u = 0; u < updates.size(); ++u)
        for (const auto &[j, coefficient] : expressions[u])
          if (!r[j].isZero())
            results[u] = sum(results[u], product(coefficient, r[j]));
      for (unsigned u = 0; u < updates.size(); ++u)
        r[updates[u].first] = std::move(results[u]);
    }
    for (const auto &[i, e] : updates)
      if (!e) {
        Row direction = zero(values.size() + 1);
        direction[i] = APInt(2, 1);
        s.rows.push_back(std::move(direction));
      }
    // Linear images preserve spans, but may change pivots or collapse rows.
    // Keep the generators through transfers; reduce only at a CFG join.
    s.reduced = false;
  }

  std::optional<Row> arithmetic(const Instruction &i) const {
    auto *b = dyn_cast<BinaryOperator>(&i);
    if (!b)
      return std::nullopt; // casts (including extensions) are forgotten
    auto a = expression(b->getOperand(0)), c = expression(b->getOperand(1));
    if (!a || !c)
      return std::nullopt;
    switch (b->getOpcode()) {
    case Instruction::Add:
    case Instruction::Sub:
      for (unsigned j = 0; j < a->size(); ++j)
        (*a)[j] =
            sum((*a)[j], b->getOpcode() == Instruction::Sub ? negative((*c)[j])
                                                            : (*c)[j]);
      return a;
    case Instruction::Mul: {
      auto *k = dyn_cast<ConstantInt>(b->getOperand(1));
      if (!k) {
        k = dyn_cast<ConstantInt>(b->getOperand(0));
        std::swap(a, c);
      }
      if (!k)
        return std::nullopt;
      for (auto &x : *a)
        x = product(x, compact(k->getValue().sext(width + 1)));
      return a;
    }
    case Instruction::Shl: {
      auto *k = dyn_cast<ConstantInt>(b->getOperand(1));
      if (!k || k->getValue().uge(width))
        return std::nullopt;
      APInt factor(width + 2, 1);
      factor <<= k->getZExtValue();
      for (auto &x : *a)
        x = product(x, factor);
      return a;
    }
    default:
      return std::nullopt; // right shifts are not affine maps
    }
  }
  void phis(Space &s, BasicBlock *dest, BasicBlock *pred) const {
    std::vector<std::pair<unsigned, std::optional<Row>>> updates;
    for (auto &p : dest->phis())
      if (auto it = index.find(&p); it != index.end())
        updates.push_back(
            {it->second, expression(p.getIncomingValueForBlock(pred))});
    assign(s, updates);
  }
  void projectHeader(Space &s) const {
    for (Row &r : s.rows)
      for (unsigned j = externalEnd; j < values.size(); ++j)
        r[j] = APInt(2, 0);
    s.reduced = false;
  }

  std::vector<Candidate> run() const {
    BasicBlock *header = loop.getHeader();
    DenseMap<BasicBlock *, Space> states;
    Space initial;
    Row anchor = zero(values.size() + 1);
    anchor.back() = APInt(2, 1);
    initial.insert(anchor);
    for (unsigned j = headerSize; j < externalEnd; ++j) {
      Row free = zero(values.size() + 1);
      free[j] = APInt(2, 1);
      initial.insert(std::move(free));
    }
    for (auto *pred : predecessors(header))
      if (!loop.contains(pred)) {
        Space edge = initial;
        phis(edge, header, pred);
        states[header].join(edge);
      }
    std::deque<BasicBlock *> work{header};
    // All merges are joins, so each strict change increases the dimension.
    // In particular header projection has at most phis+parameters+1 rows.
    while (!work.empty()) {
      auto *block = work.front();
      work.pop_front();
      Space state = states[block];
      for (auto &i : *block) {
        if (isa<PHINode>(i))
          continue;
        auto it = index.find(&i);
        if (it == index.end())
          continue;
        if (auto *select = dyn_cast<SelectInst>(&i)) {
          Space alternative = state;
          assign(state, {{it->second, expression(select->getTrueValue())}});
          assign(alternative,
                 {{it->second, expression(select->getFalseValue())}});
          state.join(alternative);
        } else
          assign(state, {{it->second, arithmetic(i)}});
      }
      for (auto *dest : successors(block))
        if (loop.contains(dest)) {
          Space edge = state;
          phis(edge, dest, block);
          if (dest == header)
            projectHeader(edge);
          if (states[dest].join(edge) && !llvm::is_contained(work, dest))
            work.push_back(dest);
        }
    }
    // Project away all body SSA values before extracting the annihilator.
    std::vector<Row> matrix;
    for (const Row &r : states[header].rows) {
      Row projected(r.begin(), r.begin() + externalEnd);
      projected.push_back(r.back());
      matrix.push_back(std::move(projected));
    }
    std::vector<Candidate> out;
    for (const Row &e : kernel(std::move(matrix), externalEnd + 1)) {
      Candidate c{header, {}, {}};
      bool hasPhi = false;
      for (unsigned j = 0; j < externalEnd; ++j) {
        APInt coefficient = e[j].sextOrTrunc(width);
        if (coefficient.isZero())
          continue;
        hasPhi |= j < headerSize;
        c.terms.push_back({values[j], coefficient});
      }
      if (!hasPhi)
        continue;
      c.allowed.push_back(ConstantRange(negative(e.back()).sextOrTrunc(width)));
      out.push_back(std::move(c));
    }
    return out;
  }
};
void analyze(Function &f, std::vector<Candidate> &out,
             const DenseSet<const Value *> *needed) {
  DominatorTree dt(f);
  LoopInfo li(dt);
  for (Loop *loop : li.getLoopsInPreorder()) {
    std::vector<unsigned> widths;
    for (auto &p : loop->getHeader()->phis())
      if (p.getType()->isIntegerTy() && (!needed || needed->contains(&p)) &&
          !llvm::is_contained(widths, p.getType()->getIntegerBitWidth()))
        widths.push_back(p.getType()->getIntegerBitWidth());
    for (unsigned w : widths) {
      auto cs = Hull(*loop, w, needed).run();
      out.insert(out.end(), std::make_move_iterator(cs.begin()),
                 std::make_move_iterator(cs.end()));
    }
  }
}
} // namespace
bool sameAffineEquality(const Candidate &a, const Candidate &b) {
  if (a.header != b.header || a.allowed.size() != 1 || b.allowed.size() != 1 ||
      !a.allowed[0].isSingleElement() || !b.allowed[0].isSingleElement())
    return false;
  unsigned w = a.allowed[0].getBitWidth();
  if (b.allowed[0].getBitWidth() != w) return false;
  using Equation = std::pair<std::map<const Value *, APInt>, APInt>;
  auto normalize = [&](const Candidate &c) -> std::optional<Equation> {
    if (c.modulus || c.ifSignedLE || c.positiveProduct || c.prefixStore ||
        c.witness || c.pointer || c.terms.empty()) return std::nullopt;
    Equation eq{{}, c.allowed[0].getLower()};
    for (const auto &[v, k] : c.terms) {
      if (!v || !v->getType()->isIntegerTy(w) || k.getBitWidth() != w)
        return std::nullopt;
      if (auto *constant = dyn_cast<ConstantInt>(v))
        eq.second -= k * constant->getValue();
      else {
        auto [it, inserted] = eq.first.try_emplace(v, APInt(w, 0));
        it->second += k;
      }
    }
    std::erase_if(eq.first, [](const auto &term) { return term.second.isZero(); });
    return eq;
  };
  auto left = normalize(a), right = normalize(b);
  return left && right && *left == *right;
}
std::vector<Candidate> affineCandidates(const Function &entry,
                                         CandidateCallOptions calls) {
  std::vector<Candidate> out;
  SmallVector<const Function *> work{&entry}, seen;
  while (!work.empty()) {
    auto *f = work.pop_back_val();
    if (f->isDeclaration() || llvm::is_contained(seen, f))
      continue;
    seen.push_back(f);
    for (auto &b : *f)
      for (auto &i : b)
        if (auto *call = dyn_cast<CallBase>(&i))
          if (auto *callee = ir::calledFunction(*call))
            work.push_back(callee);
  }
  DenseSet<const Value *> needed;
  const DenseSet<const Value *> *selection = nullptr;
  if (calls.unreachCall) {
    DenseMap<const Function *, SmallVector<const CallBase *>> sites;
    SmallVector<const Function *> targets;
    for (auto *f : seen)
      for (auto &b : *f)
        for (auto &i : b)
          if (auto *call = dyn_cast<CallBase>(&i))
            if (auto *callee = ir::calledFunction(*call)) {
              sites[callee].push_back(call);
              if (callee->getName() == "reach_error")
                targets.push_back(f);
            }
    DenseSet<const Function *> relevant;
    while (!targets.empty()) {
      auto *f = targets.pop_back_val();
      if (relevant.insert(f).second)
        for (auto *site : sites[f])
          targets.push_back(site->getFunction());
    }
    // Match the octagon call relevance: private callee loops enter through
    // actual data dependencies. Seed control predicates in property-reaching
    // functions and writes that can communicate with a later property check.
    // Keeping every such predicate/write is conservative; no path is pruned.
    SmallVector<const Value *> todo;
    if (!relevant.empty()) {
      selection = &needed;
      for (auto *f : seen)
        for (auto &b : *f)
          for (auto &i : b)
            if ((relevant.contains(f) &&
                 isa<CondBrInst, SwitchInst, IndirectBrInst>(i)) ||
                isa<StoreInst>(i))
              for (auto &v : i.operands())
                todo.push_back(v);
    }
    while (!todo.empty()) {
      auto *v = todo.pop_back_val();
      if (!needed.insert(v).second)
        continue;
      if (auto *arg = dyn_cast<Argument>(v)) {
        for (auto *site : sites[arg->getParent()])
          if (auto *actual = ir::calledArgument(*site, *arg))
            todo.push_back(actual);
      } else if (auto *call = dyn_cast<CallBase>(v)) {
        if (auto *callee = ir::calledFunction(*call))
          for (auto &b : *callee)
            if (auto *ret = dyn_cast<ReturnInst>(b.getTerminator());
                ret && ret->getReturnValue())
              todo.push_back(ret->getReturnValue());
      } else if (auto *i = dyn_cast<Instruction>(v)) {
        for (auto &operand : i->operands())
          todo.push_back(operand);
      }
    }
  }
  for (auto *f : seen)
    analyze(*const_cast<Function *>(f), out, selection);
  return out;
}
} // namespace vereda::analysis
