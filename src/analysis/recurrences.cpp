#include "analysis/recurrences.h"
#include <llvm/ADT/DenseMap.h>
#include <llvm/Analysis/AssumptionCache.h>
#include <llvm/Analysis/LoopInfo.h>
#include <llvm/Analysis/ScalarEvolution.h>
#include <llvm/Analysis/ScalarEvolutionExpressions.h>
#include <llvm/Analysis/TargetLibraryInfo.h>
#include <llvm/IR/Dominators.h>
#include <llvm/IR/Module.h>

using namespace llvm;

namespace vereda::analysis {

std::vector<Candidate> recurrenceCandidates(Function &f) {
  if (f.isDeclaration())
    return {};
  DominatorTree dt(f);
  LoopInfo li(dt);
  AssumptionCache ac(f);
  TargetLibraryInfoImpl tlii(f.getParent()->getTargetTriple());
  TargetLibraryInfo tli(tlii);
  ScalarEvolution se(f, tli, ac, dt, li);
  std::vector<Candidate> out;
  for (Loop *l : li.getLoopsInPreorder()) {
    struct Recurrence {
      PHINode *phi;
      const SCEV *start;
      APInt step;
    };
    DenseMap<unsigned, Recurrence> first; // by width
    for (PHINode &phi : l->getHeader()->phis()) {
      if (!phi.getType()->isIntegerTy())
        continue;
      auto *rec = dyn_cast<SCEVAddRecExpr>(se.getSCEV(&phi));
      if (!rec || rec->getLoop() != l || !rec->isAffine())
        continue;
      auto *step = dyn_cast<SCEVConstant>(rec->getStepRecurrence(se));
      const SCEV *start = rec->getStart();
      if (!step || !isa<SCEVConstant, SCEVUnknown>(start))
        continue;
      unsigned w = phi.getType()->getIntegerBitWidth();
      auto [base, fresh] = first.try_emplace(w, Recurrence{&phi, start, step->getAPInt()});
      if (fresh)
        continue;
      // t*x - s*y - t*a + s*c = 0, with the constant starts moved right.
      Candidate c{l->getHeader(), {}, {}};
      APInt right = APInt::getZero(w);
      auto add = [&](Value *v, const SCEV *startOf, const APInt &k) {
        c.terms.push_back({v, k});
        if (auto *known = dyn_cast<SCEVConstant>(startOf))
          right += k * known->getAPInt();
        else
          c.terms.push_back({cast<SCEVUnknown>(startOf)->getValue(), -k});
      };
      add(base->second.phi, base->second.start, step->getAPInt());
      add(&phi, start, -base->second.step);
      c.allowed.push_back(ConstantRange(right));
      out.push_back(std::move(c));
    }
  }
  return out;
}

} // namespace vereda::analysis
