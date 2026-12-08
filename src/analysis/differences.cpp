#include "analysis/differences.h"
#include <llvm/Analysis/AssumptionCache.h>
#include <llvm/Analysis/LoopInfo.h>
#include <llvm/Analysis/ScalarEvolution.h>
#include <llvm/Analysis/ScalarEvolutionExpressions.h>
#include <llvm/Analysis/TargetLibraryInfo.h>
#include <llvm/IR/Dominators.h>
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
        unsigned width = a->getType()->getIntegerBitWidth();
        APInt one(width, 1);
        Candidate c{loop->getHeader(), {}, {ConstantRange(APInt(width, 0))}};
        c.terms = {{a, one}, {b, -one},
                   {a->getIncomingValueForBlock(entry), -one},
                   {b->getIncomingValueForBlock(entry), one}};
        out.push_back(std::move(c));
      }
    }
  }
  return out;
}

} // namespace vereda::analysis
