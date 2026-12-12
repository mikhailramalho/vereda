#include "analysis/path_equalities.h"
#include <algorithm>
#include <functional>
#include <llvm/ADT/DenseMap.h>
#include <llvm/ADT/STLExtras.h>
#include <llvm/Analysis/LoopInfo.h>
#include <llvm/IR/CFG.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/Dominators.h>
#include <llvm/IR/Instructions.h>
#include <map>
#include <optional>
#include <set>

using namespace llvm;

namespace vereda::analysis {
namespace {
// Elimination uses signed integers with enough bits for every operation. The
// deltas themselves are residues; choosing their signed representatives can
// miss modular relations, but any integer kernel vector is also a modular one.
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

struct Affine {
  // Sorted by phi index; only nonzero coefficients are stored.
  SmallVector<std::pair<unsigned, APInt>, 2> coefficients;
  APInt constant;
};
struct Path {
  DenseMap<const BasicBlock *, const BasicBlock *> predecessor;
  DenseMap<const Value *, bool> choices;
};

// The values with several uses already interpreted on one path.
using Memo = DenseMap<const Value *, Affine>;
using PhiIndex = DenseMap<const Value *, unsigned>;
std::optional<Affine> expression(Value *v, const PhiIndex &phiIndex,
                                 const Path &path, unsigned w, Memo &memo);

// Only wrapping affine operations are interpreted. A merge uses this path's
// incoming edge; selects are split on their condition just like CFG branches.
std::optional<Affine> interpret(Value *v, const PhiIndex &phiIndex,
                                const Path &path, unsigned w, Memo &memo) {
  if (auto *p = dyn_cast<PHINode>(v)) {
    auto edge = path.predecessor.find(p->getParent());
    if (edge == path.predecessor.end())
      return std::nullopt;
    return expression(p->getIncomingValueForBlock(edge->second), phiIndex, path,
                      w, memo);
  }
  if (auto *s = dyn_cast<SelectInst>(v)) {
    auto choice = path.choices.find(s->getCondition());
    if (choice == path.choices.end())
      return std::nullopt;
    return expression(choice->second ? s->getTrueValue() : s->getFalseValue(),
                      phiIndex, path, w, memo);
  }
  auto *b = dyn_cast<BinaryOperator>(v);
  if (!b || b->getType()->getIntegerBitWidth() != w ||
      (b->getOpcode() != Instruction::Add &&
       b->getOpcode() != Instruction::Sub &&
       b->getOpcode() != Instruction::Mul))
    return std::nullopt;
  auto a = expression(b->getOperand(0), phiIndex, path, w, memo);
  auto c = expression(b->getOperand(1), phiIndex, path, w, memo);
  if (!a || !c)
    return std::nullopt;
  if (b->getOpcode() == Instruction::Mul) {
    if (a->coefficients.empty())
      std::swap(a, c);
    if (!c->coefficients.empty())
      return std::nullopt;
    if (c->constant.isZero()) {
      a->coefficients.clear();
      a->constant = APInt(w, 0);
    } else {
      for (auto &[idx, k] : a->coefficients)
        k *= c->constant;
      llvm::erase_if(a->coefficients,
                     [](const auto &term) { return term.second.isZero(); });
      a->constant *= c->constant;
    }
  } else {
    bool sub = b->getOpcode() == Instruction::Sub;
    SmallVector<std::pair<unsigned, APInt>, 2> merged;
    merged.reserve(a->coefficients.size() + c->coefficients.size());
    auto itA = a->coefficients.begin(), endA = a->coefficients.end();
    auto itC = c->coefficients.begin(), endC = c->coefficients.end();
    while (itA != endA && itC != endC) {
      if (itA->first < itC->first) {
        merged.push_back(std::move(*itA++));
      } else if (itC->first < itA->first) {
        merged.push_back({itC->first, sub ? -itC->second : itC->second});
        ++itC;
      } else {
        APInt combined =
            itA->second + (sub ? -itC->second : itC->second);
        if (!combined.isZero())
          merged.push_back({itA->first, std::move(combined)});
        ++itA;
        ++itC;
      }
    }
    while (itA != endA)
      merged.push_back(std::move(*itA++));
    while (itC != endC) {
      merged.push_back({itC->first, sub ? -itC->second : itC->second});
      ++itC;
    }
    a->coefficients = std::move(merged);
    a->constant += sub ? -c->constant : c->constant;
  }
  return a;
}

// A value used twice is interpreted once per path: a body such as
// a += b; b += a; shares every sum, and its tree doubles with each line.
std::optional<Affine> expression(Value *v, const PhiIndex &phiIndex,
                                 const Path &path, unsigned w, Memo &memo) {
  if (auto *c = dyn_cast<ConstantInt>(v)) {
    if (c->getBitWidth() != w)
      return std::nullopt;
    return Affine{{}, c->getValue()};
  }
  if (auto it = phiIndex.find(v); it != phiIndex.end())
    return Affine{{{it->second, APInt(w, 1)}}, APInt(w, 0)};
  if (!isa<Instruction>(v) || v->hasOneUse())
    return interpret(v, phiIndex, path, w, memo);
  if (auto known = memo.find(v); known != memo.end())
    return known->second;
  auto result = interpret(v, phiIndex, path, w, memo);
  if (result)
    memo.try_emplace(v, *result);
  return result;
}

bool deltas(Loop &loop, ArrayRef<PHINode *> phis,
            std::vector<std::vector<APInt>> &rows) {
  unsigned w = phis.front()->getType()->getIntegerBitWidth();
  PhiIndex phiIndex;
  phiIndex.reserve(phis.size());
  for (unsigned i = 0; i < phis.size(); ++i)
    phiIndex.try_emplace(phis[i], i);
  struct RowLess {
    bool operator()(const std::vector<APInt> &a,
                    const std::vector<APInt> &b) const {
      for (size_t i = 0; i < a.size(); ++i)
        if (a[i] != b[i])
          return a[i].ult(b[i]);
      return false;
    }
  };
  std::set<std::vector<APInt>, RowLess> seenRows;
  // Each branch or select doubles the paths. Give up on a loop past this
  // many block visits rather than enumerate an exponential number of them.
  unsigned visits = 0;
  constexpr unsigned MaxVisits = 4096;
  std::function<bool(BasicBlock *, BasicBlock::iterator, Path)> visit;
  visit = [&](BasicBlock *block, BasicBlock::iterator it, Path path) {
    if (++visits > MaxVisits)
      return false;
    for (; it != block->end(); ++it) {
      if (auto *s = dyn_cast<SelectInst>(&*it)) {
        Value *condition = s->getCondition();
        if (!path.choices.count(condition)) {
          auto next = std::next(it);
          path.choices[condition] = false;
          if (!visit(block, next, path))
            return false;
          path.choices[condition] = true;
          return visit(block, next, std::move(path));
        }
      }
    }
    Instruction *terminator = block->getTerminator();
    if (!isa<UncondBrInst, CondBrInst, SwitchInst, ReturnInst, UnreachableInst>(
            terminator))
      return false;
    for (unsigned edge = 0; edge < terminator->getNumSuccessors(); ++edge) {
      Path next = path;
      if (auto *conditional = dyn_cast<CondBrInst>(terminator)) {
        bool choice = edge == 0;
        auto old = next.choices.find(conditional->getCondition());
        if (old != next.choices.end() && old->second != choice)
          continue;
        next.choices[conditional->getCondition()] = choice;
      }
      BasicBlock *succ = terminator->getSuccessor(edge);
      if (succ == loop.getHeader()) {
        std::vector<APInt> row;
        row.reserve(phis.size());
        Memo memo;
        for (unsigned i = 0; i < phis.size(); ++i) {
          auto x = expression(phis[i]->getIncomingValueForBlock(block), phiIndex,
                              next, w, memo);
          if (!x || x->coefficients.size() != 1 ||
              x->coefficients[0].first != i ||
              !x->coefficients[0].second.isOne())
            return false;
          row.push_back(std::move(x->constant));
        }
        if (seenRows.insert(row).second)
          rows.push_back(std::move(row));
      } else if (loop.contains(succ)) {
        // A flat natural loop has no cycles after removing its back edges.
        if (next.predecessor.count(succ))
          return false;
        next.predecessor[succ] = block;
        if (!visit(succ, succ->begin(), std::move(next)))
          return false;
      }
    }
    return true;
  };
  Path initial;
  return visit(loop.getHeader(), loop.getHeader()->begin(),
               std::move(initial)) &&
         !rows.empty();
}
} // namespace

std::vector<Candidate> pathEqualityCandidates(Function &f) {
  DominatorTree dt(f);
  LoopInfo li(dt);
  std::vector<Candidate> out;
  for (Loop *loop : li.getLoopsInPreorder()) {
    BasicBlock *entry = loop->getLoopPreheader();
    if (!entry || !loop->getSubLoops().empty())
      continue;
    // Widths have separate modular arithmetic. A failure to extract any phi
    // discards the loop, rather than omitting a path or a carried counter.
    std::map<unsigned, SmallVector<PHINode *>> groups;
    for (PHINode &phi : loop->getHeader()->phis())
      if (phi.getType()->isIntegerTy())
        groups[phi.getType()->getIntegerBitWidth()].push_back(&phi);
    std::map<unsigned, std::vector<std::vector<APInt>>> matrices;
    bool supported = true;
    for (auto &[w, phis] : groups)
      if (!deltas(*loop, phis, matrices[w])) {
        supported = false;
        break;
      }
    if (!supported)
      continue;
    unsigned proposed = 0;
    for (auto &[w, phis] : groups) {
      for (const auto &v : kernel(std::move(matrices[w]), phis.size())) {
        if (proposed == 4)
          break;
        if (llvm::any_of(v, [](const APInt &x) {
              return x.getSignificantBits() > 5 || x.getSExtValue() < -8 ||
                     x.getSExtValue() > 8;
            }))
          continue;
        Candidate c{loop->getHeader(), {}, {}};
        APInt right(w, 0);
        DenseMap<const Value *, APInt> entries;
        SmallVector<const Value *> entryOrder;
        for (unsigned i = 0; i < phis.size(); ++i) {
          APInt k = v[i].sextOrTrunc(w);
          if (k.isZero())
            continue;
          c.terms.push_back({phis[i], k});
          Value *initial = phis[i]->getIncomingValueForBlock(entry);
          if (auto *constant = dyn_cast<ConstantInt>(initial)) {
            right += k * constant->getValue();
          } else {
            auto [position, fresh] = entries.try_emplace(initial, APInt(w, 0));
            if (fresh)
              entryOrder.push_back(initial);
            position->second -= k;
          }
        }
        // Equal entry values cancel before encoding. Keep any combined entry
        // coefficient in pieces of at most eight, just like the phi terms.
        for (const Value *initial : entryOrder) {
          APInt k = entries.find(initial)->second;
          if (w >= 5) {
            APInt eight(w, 8);
            while (k.sgt(eight)) {
              c.terms.push_back({initial, eight});
              k -= eight;
            }
            while (k.slt(-eight)) {
              c.terms.push_back({initial, -eight});
              k += eight;
            }
          }
          if (!k.isZero())
            c.terms.push_back({initial, k});
        }
        std::stable_partition(
            c.terms.begin(), c.terms.end(),
            [](const auto &term) { return !term.second.isNegative(); });
        c.allowed.push_back(ConstantRange(right));
        if (!c.terms.empty()) {
          out.push_back(std::move(c));
          ++proposed;
        }
      }
    }
  }
  return out;
}
} // namespace vereda::analysis
