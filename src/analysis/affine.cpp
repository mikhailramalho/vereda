#include "analysis/affine.h"
#include <algorithm>
#include <deque>
#include <llvm/ADT/DenseMap.h>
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
APInt compact(APInt x) {
  return x.sextOrTrunc(std::max(2u, x.getSignificantBits()));
}
APInt negative(const APInt &x) { return compact(-x.sext(x.getBitWidth() + 1)); }
APInt product(const APInt &a, const APInt &b) {
  unsigned w = a.getBitWidth() + b.getBitWidth();
  return compact(a.sext(w) * b.sext(w));
}
APInt sum(const APInt &a, const APInt &b) {
  unsigned w = std::max(a.getBitWidth(), b.getBitWidth()) + 1;
  return compact(a.sext(w) + b.sext(w));
}
void primitive(std::vector<APInt> &row) {
  unsigned w = 2;
  for (const APInt &x : row)
    w = std::max(w, x.getBitWidth() + 1);
  APInt gcd(w, 0);
  for (const APInt &x : row)
    gcd = APIntOps::GreatestCommonDivisor(gcd, x.sext(w).abs());
  if (gcd.isZero())
    return;
  for (APInt &x : row)
    x = compact(x.sext(w).sdiv(gcd));
}
std::vector<std::vector<APInt>> kernel(std::vector<std::vector<APInt>> rows,
                                       unsigned columns) {
  std::vector<unsigned> pivots;
  for (unsigned col = 0; col < columns && pivots.size() < rows.size(); ++col) {
    unsigned p = pivots.size(), r = p;
    while (r < rows.size() && rows[r][col].isZero())
      ++r;
    if (r == rows.size())
      continue;
    std::swap(rows[p], rows[r]);
    primitive(rows[p]);
    for (r = p + 1; r < rows.size(); ++r) {
      APInt factor = rows[r][col];
      for (unsigned j = col; j < columns; ++j)
        rows[r][j] = sum(product(rows[r][j], rows[p][col]),
                         negative(product(rows[p][j], factor)));
      primitive(rows[r]);
    }
    pivots.push_back(col);
  }
  std::vector<std::vector<APInt>> out;
  for (unsigned free = 0; free < columns; ++free) {
    if (llvm::is_contained(pivots, free))
      continue;
    std::vector<APInt> v(columns, APInt(2, 0));
    v[free] = APInt(2, 1);
    for (unsigned i = pivots.size(); i-- > 0;) {
      unsigned p = pivots[i];
      APInt right(2, 0);
      for (unsigned j = p + 1; j < columns; ++j)
        right = sum(right, product(rows[i][j], v[j]));
      for (APInt &x : v)
        x = product(x, rows[i][p]);
      v[p] = negative(right);
      primitive(v);
    }
    auto first = llvm::find_if(v, [](const APInt &x) { return !x.isZero(); });
    if (first != v.end() && first->isNegative())
      for (APInt &x : v)
        x = negative(x);
    out.push_back(std::move(v));
  }
  return out;
}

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
    bool changed = false;
    for (const Row &r : other.rows)
      changed |= insert(r);
    return changed;
  }
};
struct Hull {
  Loop &loop;
  unsigned width;
  std::vector<const Value *> values;
  DenseMap<const Value *, unsigned> index;
  unsigned headerSize = 0;
  unsigned externalEnd = 0;
  void add(const Value *v) {
    if (!v->getType()->isIntegerTy(width) || isa<Constant>(v) ||
        index.count(v))
      return;
    index[v] = values.size();
    values.push_back(v);
  }
  Hull(Loop &l, unsigned w) : loop(l), width(w) {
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
    Space next;
    for (const Row &r : s.rows) {
      Row image = r;
      for (const auto &[i, e] : updates) {
        image[i] = APInt(2, 0);
        if (e)
          for (unsigned j = 0; j < r.size(); ++j)
            image[i] = sum(image[i], product((*e)[j], r[j]));
      }
      next.insert(std::move(image));
    }
    if (!s.rows.empty())
      for (const auto &[i, e] : updates)
        if (!e) {
          Row direction = zero(values.size() + 1);
          direction[i] = APInt(2, 1);
          next.insert(std::move(direction));
        }
    s = std::move(next);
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
    Space next;
    for (Row r : s.rows) {
      for (unsigned j = externalEnd; j < values.size(); ++j)
        r[j] = APInt(2, 0);
      next.insert(std::move(r));
    }
    s = std::move(next);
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
void analyze(Function &f, std::vector<Candidate> &out) {
  DominatorTree dt(f);
  LoopInfo li(dt);
  for (Loop *loop : li.getLoopsInPreorder()) {
    std::vector<unsigned> widths;
    for (auto &p : loop->getHeader()->phis())
      if (p.getType()->isIntegerTy() &&
          !llvm::is_contained(widths, p.getType()->getIntegerBitWidth()))
        widths.push_back(p.getType()->getIntegerBitWidth());
    for (unsigned w : widths) {
      auto cs = Hull(*loop, w).run();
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
std::vector<Candidate> affineCandidates(const Function &entry) {
  std::vector<Candidate> out;
  SmallVector<const Function *> work{&entry}, seen;
  while (!work.empty()) {
    auto *f = work.pop_back_val();
    if (f->isDeclaration() || llvm::is_contained(seen, f))
      continue;
    seen.push_back(f);
    analyze(*const_cast<Function *>(f), out);
    for (auto &b : *f)
      for (auto &i : b)
        if (auto *call = dyn_cast<CallBase>(&i))
          if (auto *callee = call->getCalledFunction())
            work.push_back(callee);
  }
  return out;
}
} // namespace vereda::analysis
