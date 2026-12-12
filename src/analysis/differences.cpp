#include "analysis/differences.h"
#include "analysis/recurrences.h"
#include <algorithm>
#include <llvm/ADT/DenseMap.h>
#include <llvm/ADT/SmallPtrSet.h>
#include <llvm/Analysis/AssumptionCache.h>
#include <llvm/Analysis/LoopInfo.h>
#include <llvm/Analysis/ScalarEvolution.h>
#include <llvm/Analysis/ScalarEvolutionExpressions.h>
#include <llvm/Analysis/TargetLibraryInfo.h>
#include <llvm/IR/Dominators.h>
#include <map>
#include <numeric>
#include <set>
#include <tuple>
#include <utility>

using namespace llvm;

namespace vereda::analysis {

// Expand wrapping sums without interpreting header phis as recurrences.
// Every other body value is an opaque, shared leaf. Equality here therefore
// holds for arbitrary header values, independently of candidate assumptions.
class BodyTerms {
  ScalarEvolution &se;
  DenseMap<Value *, const SCEV *> cache;

public:
  explicit BodyTerms(ScalarEvolution &se) : se(se) {}
  const SCEV *get(Value *value) {
    if (auto it = cache.find(value); it != cache.end())
      return it->second;
    if (isa<UndefValue, PoisonValue>(value))
      return nullptr;
    const SCEV *term = nullptr;
    if (auto *c = dyn_cast<ConstantInt>(value))
      term = se.getConstant(c);
    else if (auto *op = dyn_cast<BinaryOperator>(value)) {
      if (op->getOpcode() == Instruction::Add ||
          op->getOpcode() == Instruction::Sub) {
        const SCEV *a = get(op->getOperand(0)), *b = get(op->getOperand(1));
        if (!a || !b)
          return cache[value] = nullptr;
        term = op->getOpcode() == Instruction::Add ? se.getAddExpr(a, b)
                                                  : se.getMinusSCEV(a, b);
      }
    }
    if (!term)
      term = se.getUnknown(value);
    cache[value] = term;
    return term;
  }
};

// SCEV cancels matching wrapping arithmetic. Merge phis and selects that it
// leaves opaque are compared on each matching incoming edge or condition.
static bool preserved(Value *a, Value *b, const SCEV *difference,
                      ScalarEvolution &se, Loop &loop,
                      std::set<std::pair<Value *, Value *>> &active,
                      BodyTerms *body = nullptr) {
  const SCEV *ta = body ? body->get(a) : se.getSCEV(a);
  const SCEV *tb = body ? body->get(b) : se.getSCEV(b);
  if (ta && tb && se.getMinusSCEV(ta, tb) == difference)
    return true;
  if (!active.emplace(a, b).second)
    return false;
  bool result = false;
  auto *pa = dyn_cast<PHINode>(a);
  auto *pb = dyn_cast<PHINode>(b);
  if (pa && pb && pa->getParent() == pb->getParent() &&
      pa->getParent() != loop.getHeader() && loop.contains(pa)) {
    result = true;
    for (unsigned i = 0; i < pa->getNumIncomingValues(); ++i) {
      int j = pb->getBasicBlockIndex(pa->getIncomingBlock(i));
      if (j < 0 || !preserved(pa->getIncomingValue(i), pb->getIncomingValue(j),
                              difference, se, loop, active, body)) {
        result = false;
        break;
      }
    }
  } else if (auto *sa = dyn_cast<SelectInst>(a)) {
    if (auto *sb = dyn_cast<SelectInst>(b))
      if (sa->getCondition() == sb->getCondition() &&
          (!body || !isa<UndefValue, PoisonValue>(sa->getCondition())))
        result = preserved(sa->getTrueValue(), sb->getTrueValue(), difference,
                           se, loop, active, body) &&
                 preserved(sa->getFalseValue(), sb->getFalseValue(), difference,
                           se, loop, active, body);
  }
  active.erase({a, b});
  return result;
}

// Canonical interned delta-tree signature for a header phi's backedge update.
// Each node is either a SCEV leaf (se.getMinusSCEV(se.getSCEV(v), se.getSCEV(phi))),
// a merge phi in a non-header block of the loop, or a select instruction.
// Single-value merges and selects with identical children collapse to their
// child signature so a simplified SCEV leaf and an expanded branch land in the
// same bucket; exact pairwise preserved() still verifies every matched pair.
class DeltaTreeTable {
  DenseMap<const SCEV *, unsigned> leafIds;
  std::map<std::pair<const BasicBlock *, SmallVector<std::pair<const BasicBlock *, unsigned>, 4>>,
           unsigned>
      phiIds;
  std::map<std::tuple<const Value *, unsigned, unsigned>, unsigned> selectIds;
  unsigned nextId = 0;

public:
  unsigned leaf(const SCEV *delta) {
    auto [it, inserted] = leafIds.try_emplace(delta, nextId);
    if (inserted)
      ++nextId;
    return it->second;
  }

  unsigned phi(const BasicBlock *block,
               SmallVector<std::pair<const BasicBlock *, unsigned>, 4> incoming) {
    auto [it, inserted] = phiIds.try_emplace({block, std::move(incoming)}, nextId);
    if (inserted)
      ++nextId;
    return it->second;
  }

  unsigned select(const Value *cond, unsigned trueId, unsigned falseId) {
    auto [it, inserted] = selectIds.try_emplace({cond, trueId, falseId}, nextId);
    if (inserted)
      ++nextId;
    return it->second;
  }
};

std::vector<Candidate> differenceCandidates(Function &f) {
  if (f.isDeclaration())
    return {};
  DominatorTree dt(f);
  LoopInfo li(dt);
  AssumptionCache ac(f);
  TargetLibraryInfoImpl tlii(f.getParent()->getTargetTriple());
  TargetLibraryInfo tli(tlii);
  ScalarEvolution se(f, tli, ac, dt, li);
  std::vector<Candidate> out;
  for (Loop *loop : li.getLoopsInPreorder()) {
    BasicBlock *entry = loop->getLoopPreheader();
    if (!entry)
      continue;
    BodyTerms body(se);
    SmallVector<PHINode *> phis;
    for (PHINode &phi : loop->getHeader()->phis())
      if (phi.getType()->isIntegerTy())
        phis.push_back(&phi);
    if (phis.size() < 2)
      continue;
    auto propose = [&](PHINode *a, PHINode *b) {
      unsigned width = a->getType()->getIntegerBitWidth();
      APInt one(width, 1);
      Candidate c{loop->getHeader(), {}, {ConstantRange(APInt(width, 0))}};
      c.terms = {{a, one}, {b, -one},
                 {a->getIncomingValueForBlock(entry), -one},
                 {b->getIncomingValueForBlock(entry), one}};
      out.push_back(std::move(c));
    };
    SmallVector<BasicBlock *, 4> backedges;
    for (unsigned k = 0; k < phis[0]->getNumIncomingValues(); ++k) {
      BasicBlock *block = phis[0]->getIncomingBlock(k);
      if (loop->contains(block) && !llvm::is_contained(backedges, block))
        backedges.push_back(block);
    }
    // Phis that add the same term on every path keep their differences
    // whatever else is assumed, so the step never refutes one of these
    // equalities, and n such phis need only the n - 1 that tie each to the
    // first: they imply the rest. Uninitialized starts are left out, as the
    // step ignores a candidate over one (docs/survey/2026-12-10-difference-classes.md).
    SmallVector<bool> validStart;
    SmallVector<std::optional<APInt>> steps;
    SmallVector<const SCEV *> phiSCEVs;
    validStart.reserve(phis.size());
    steps.reserve(phis.size());
    phiSCEVs.reserve(phis.size());
    for (PHINode *phi : phis) {
      bool valid = isa<Instruction, Argument, ConstantInt>(phi->getIncomingValueForBlock(entry));
      validStart.push_back(valid);
      steps.push_back(valid ? constantStep(*phi, *loop) : std::nullopt);
      phiSCEVs.push_back(se.getSCEV(phi));
    }
    SmallVector<unsigned> parent(phis.size());
    std::iota(parent.begin(), parent.end(), 0);
    auto root = [&](unsigned i) {
      while (parent[i] != i)
        i = parent[i];
      return i;
    };
    auto unite = [&](unsigned i, unsigned j) {
      unsigned x = root(i), y = root(j);
      parent[std::max(x, y)] = std::min(x, y);
    };
    auto checkHolds = [&](unsigned i, unsigned j) {
      PHINode *a = phis[i], *b = phis[j];
      const SCEV *difference = se.getMinusSCEV(phiSCEVs[i], phiSCEVs[j]);
      for (BasicBlock *block : backedges) {
        std::set<std::pair<Value *, Value *>> active;
        if (!preserved(a->getIncomingValueForBlock(block),
                       b->getIncomingValueForBlock(block),
                       difference, se, *loop, active))
          return false;
      }
      return true;
    };
    auto sameConstStep = [&](unsigned i, unsigned j) {
      return steps[i] && steps[j] && *steps[i] == *steps[j];
    };
    auto sameBodyStep = [&](unsigned i, unsigned j) {
      if (!validStart[i] || !validStart[j])
        return false;
      PHINode *a = phis[i], *b = phis[j];
      const SCEV *headerDifference =
          se.getMinusSCEV(se.getUnknown(a), se.getUnknown(b));
      for (BasicBlock *block : backedges) {
        std::set<std::pair<Value *, Value *>> active;
        if (!preserved(a->getIncomingValueForBlock(block),
                       b->getIncomingValueForBlock(block),
                       headerDifference, se, *loop, active, &body))
          return false;
      }
      return true;
    };

    // Group header phis by integer type, then bucket by backedge delta-tree
    // signature so only pairs whose updates can match are compared.
    DenseMap<Type *, SmallVector<unsigned>> byType;
    SmallVector<Type *, 4> typeOrder;
    for (unsigned i = 0; i < phis.size(); ++i) {
      Type *ty = phis[i]->getType();
      auto [it, inserted] = byType.try_emplace(ty);
      if (inserted)
        typeOrder.push_back(ty);
      it->second.push_back(i);
    }

    SmallVector<std::pair<unsigned, unsigned>> proposedPairs;
    DeltaTreeTable table;
    for (Type *ty : typeOrder) {
      const auto &group = byType[ty];
      if (group.size() < 2)
        continue;
      using Key = SmallVector<unsigned, 4>;
      std::map<Key, SmallVector<unsigned>> buckets;
      SmallVector<unsigned> ambiguousPhis;

      for (unsigned idx : group) {
        PHINode *phi = phis[idx];
        const SCEV *phiSCEV = phiSCEVs[idx];
        SmallPtrSet<const Value *, 8> visiting;
        DenseMap<Value *, unsigned> memo;
        bool ambiguous = false;

        auto sig = [&](auto &&self, Value *v, unsigned depth) -> unsigned {
          if (depth > 0)
            if (auto it = memo.find(v); it != memo.end())
              return it->second;
          if (auto *p = dyn_cast<PHINode>(v);
              p && p->getParent() != loop->getHeader() && loop->contains(p)) {
            const SCEV *sv = se.getSCEV(p);
            if (isa<SCEVAddRecExpr>(sv))
              return table.leaf(se.getMinusSCEV(sv, phiSCEV));
            if (!visiting.insert(p).second)
              return table.leaf(se.getMinusSCEV(sv, phiSCEV));
            SmallVector<std::pair<const BasicBlock *, Value *>, 4> edges;
            edges.reserve(p->getNumIncomingValues());
            for (unsigned e = 0; e < p->getNumIncomingValues(); ++e)
              edges.push_back({p->getIncomingBlock(e), p->getIncomingValue(e)});
            llvm::sort(edges, [](const auto &l, const auto &r) {
              return l.first < r.first;
            });
            SmallVector<std::pair<const BasicBlock *, unsigned>, 4> children;
            children.reserve(edges.size());
            for (const auto &[pred, val] : edges)
              children.push_back({pred, self(self, val, depth + 1)});
            visiting.erase(p);
            bool allSame = !children.empty() &&
                           llvm::all_of(children, [&](const auto &c) {
                             return c.second == children.front().second;
                           });
            unsigned id = allSame ? children.front().second
                                  : table.phi(p->getParent(), std::move(children));
            // A simplified SCEV can match directly on this latch while
            // another latch requires structural recursion. This also applies
            // at depth zero: whole-loop tree/leaf keys cannot mix per latch.
            if (!allSame && sv != se.getUnknown(p))
              ambiguous = true;
            if (depth > 0)
              memo[v] = id;
            return id;
          }
          if (auto *s = dyn_cast<SelectInst>(v)) {
            const SCEV *sv = se.getSCEV(s);
            if (!visiting.insert(s).second)
              return table.leaf(se.getMinusSCEV(sv, phiSCEV));
            unsigned tId = self(self, s->getTrueValue(), depth + 1);
            unsigned fId = self(self, s->getFalseValue(), depth + 1);
            visiting.erase(s);
            unsigned id = (tId == fId) ? tId : table.select(s->getCondition(), tId, fId);
            if (tId != fId && sv != se.getUnknown(s))
              ambiguous = true;
            if (depth > 0)
              memo[v] = id;
            return id;
          }
          unsigned id = table.leaf(se.getMinusSCEV(se.getSCEV(v), phiSCEV));
          if (depth > 0)
            memo[v] = id;
          return id;
        };

        Key treeKey, leafKey;
        treeKey.reserve(backedges.size());
        leafKey.reserve(backedges.size());
        for (BasicBlock *block : backedges) {
          Value *v = phi->getIncomingValueForBlock(block);
          treeKey.push_back(sig(sig, v, 0));
          leafKey.push_back(table.leaf(se.getMinusSCEV(se.getSCEV(v), phiSCEV)));
        }
        buckets[treeKey].push_back(idx);
        if (leafKey != treeKey)
          buckets[leafKey].push_back(idx);
        if (ambiguous)
          ambiguousPhis.push_back(idx);
      }

      auto checkPair = [&](unsigned a, unsigned b) {
        if (a > b)
          std::swap(a, b);
        if (!checkHolds(a, b))
          return;
        if (sameConstStep(a, b) || sameBodyStep(a, b))
          unite(a, b);
        else
          proposedPairs.push_back({a, b});
      };

      struct SameStepClass {
        SmallVector<unsigned> members;
        bool pureConstStep = true;
        bool pureBodyStep = true;
      };
      for (const auto &[key, bucket] : buckets) {
        if (bucket.size() < 2)
          continue;
        SmallVector<SameStepClass> classes;
        for (unsigned j : bucket) {
          bool joined = false;
          for (SameStepClass &cls : classes) {
            unsigned rep = cls.members[0];
            if (checkHolds(rep, j)) {
              bool cs = sameConstStep(rep, j);
              bool bs = !cs && sameBodyStep(rep, j);
              if (cs && cls.pureConstStep) {
                unite(rep, j);
                if (!joined) {
                  cls.members.push_back(j);
                  cls.pureBodyStep = false;
                  joined = true;
                }
                continue;
              }
              if (bs && cls.pureBodyStep) {
                unite(rep, j);
                if (!joined) {
                  cls.members.push_back(j);
                  cls.pureConstStep = false;
                  joined = true;
                }
                continue;
              }
              if (cs || bs)
                unite(rep, j);
              else
                proposedPairs.push_back({rep, j});
            }
            for (unsigned r = 1; r < cls.members.size(); ++r)
              checkPair(cls.members[r], j);
          }
          if (!joined)
            classes.push_back(SameStepClass{{j}, true, true});
        }
      }

      for (unsigned idx : ambiguousPhis)
        for (unsigned other : group)
          if (other != idx)
            checkPair(idx, other);
    }

    llvm::sort(proposedPairs);
    proposedPairs.erase(std::unique(proposedPairs.begin(), proposedPairs.end()),
                        proposedPairs.end());
    for (const auto &[i, j] : proposedPairs)
      propose(phis[i], phis[j]);
    for (unsigned j = 0; j < phis.size(); ++j)
      if (unsigned i = root(j); i != j)
        propose(phis[i], phis[j]);
  }
  return out;
}

} // namespace vereda::analysis
