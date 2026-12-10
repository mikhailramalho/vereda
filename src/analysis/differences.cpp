#include "analysis/differences.h"
#include "analysis/recurrences.h"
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

// SCEV cancels matching wrapping arithmetic. Merge phis and selects that it
// leaves opaque are compared on each matching incoming edge or condition.
static bool preserved(Value *a, Value *b, const SCEV *difference,
                      ScalarEvolution &se, Loop &loop,
                      std::set<std::pair<Value *, Value *>> &active) {
  if (se.getMinusSCEV(se.getSCEV(a), se.getSCEV(b)) == difference)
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
                              difference, se, loop, active)) {
        result = false;
        break;
      }
    }
  } else if (auto *sa = dyn_cast<SelectInst>(a)) {
    if (auto *sb = dyn_cast<SelectInst>(b))
      if (sa->getCondition() == sb->getCondition())
        result = preserved(sa->getTrueValue(), sb->getTrueValue(), difference,
                           se, loop, active) &&
                 preserved(sa->getFalseValue(), sb->getFalseValue(), difference,
                           se, loop, active);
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
    // Phis that add the same constant on every path keep their differences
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
        if (steps[i] && steps[j] && *steps[i] == *steps[j]) {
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
