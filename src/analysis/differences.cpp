#include "analysis/differences.h"
#include "analysis/recurrences.h"
#include <llvm/ADT/DenseMap.h>
#include <llvm/Analysis/AssumptionCache.h>
#include <llvm/Analysis/LoopInfo.h>
#include <llvm/Analysis/ScalarEvolution.h>
#include <llvm/Analysis/ScalarEvolutionExpressions.h>
#include <llvm/Analysis/TargetLibraryInfo.h>
#include <llvm/IR/Dominators.h>
#include <numeric>
#include <set>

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
    auto propose = [&](PHINode *a, PHINode *b) {
      unsigned width = a->getType()->getIntegerBitWidth();
      APInt one(width, 1);
      Candidate c{loop->getHeader(), {}, {ConstantRange(APInt(width, 0))}};
      c.terms = {{a, one}, {b, -one},
                 {a->getIncomingValueForBlock(entry), -one},
                 {b->getIncomingValueForBlock(entry), one}};
      out.push_back(std::move(c));
    };
    // Phis that add the same term on every path keep their differences
    // whatever else is assumed, so the step never refutes one of these
    // equalities, and n such phis need only the n - 1 that tie each to the
    // first: they imply the rest. Uninitialized starts are left out, as the
    // step ignores a candidate over one (docs/survey/2026-12-10-difference-classes.md).
    SmallVector<std::optional<APInt>> steps;
    for (PHINode *phi : phis)
      steps.push_back(isa<Instruction, Argument, ConstantInt>(phi->getIncomingValueForBlock(entry))
                          ? constantStep(*phi, *loop)
                          : std::nullopt);
    SmallVector<unsigned> parent(phis.size());
    std::iota(parent.begin(), parent.end(), 0);
    auto root = [&](unsigned i) {
      while (parent[i] != i)
        i = parent[i];
      return i;
    };
    for (unsigned i = 0; i < phis.size(); ++i) {
      for (unsigned j = i + 1; j < phis.size(); ++j) {
        PHINode *a = phis[i], *b = phis[j];
        if (a->getType() != b->getType())
          continue;
        const SCEV *difference = se.getMinusSCEV(se.getSCEV(a), se.getSCEV(b));
        bool holds = true;
        for (unsigned k = 0; k < a->getNumIncomingValues(); ++k) {
          BasicBlock *block = a->getIncomingBlock(k);
          if (!loop->contains(block))
            continue;
          std::set<std::pair<Value *, Value *>> active;
          if (!preserved(a->getIncomingValue(k), b->getIncomingValueForBlock(block),
                         difference, se, *loop, active)) {
            holds = false;
            break;
          }
        }
        if (!holds)
          continue;
        bool sameStep = steps[i] && steps[j] && *steps[i] == *steps[j];
        if (!sameStep &&
            isa<Instruction, Argument, ConstantInt>(a->getIncomingValueForBlock(entry)) &&
            isa<Instruction, Argument, ConstantInt>(b->getIncomingValueForBlock(entry))) {
          sameStep = true;
          const SCEV *headerDifference =
              se.getMinusSCEV(se.getUnknown(a), se.getUnknown(b));
          for (unsigned k = 0; k < a->getNumIncomingValues(); ++k) {
            BasicBlock *block = a->getIncomingBlock(k);
            if (!loop->contains(block))
              continue;
            std::set<std::pair<Value *, Value *>> active;
            if (!preserved(a->getIncomingValue(k), b->getIncomingValueForBlock(block),
                           headerDifference, se, *loop, active, &body)) {
              sameStep = false;
              break;
            }
          }
        }
        if (sameStep) {
          unsigned x = root(i), y = root(j);
          parent[std::max(x, y)] = std::min(x, y);
        } else
          propose(a, b);
      }
    }
    for (unsigned j = 0; j < phis.size(); ++j)
      if (unsigned i = root(j); i != j)
        propose(phis[i], phis[j]);
  }
  return out;
}

} // namespace vereda::analysis
