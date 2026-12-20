// Stage walker: synthesises lexicographic rankings on one loop transition.
#pragma once
#include "walker/walker.h"
#include "analysis/loops.h"
#include <llvm/ADT/STLFunctionalExtras.h>
#include <llvm/Analysis/LoopInfo.h>
namespace vereda::walker {
// Reused only while the prover's analyses of this unchanged function live.
struct RankingAnalysis {
  llvm::DominatorTree &dt;
  llvm::LoopInfo &li;
  analysis::Loops &loops;
  std::shared_ptr<TransitionAnalysis> transition;
  std::optional<bool> totalFunction;
  RankingAnalysis(llvm::Function &f, llvm::DominatorTree &dt, llvm::LoopInfo &li,
                  analysis::Loops &loops)
      : dt(dt), li(li), loops(loops), transition(transitionAnalysis(f, dt, li, loops)) {}
};

// Proves strict descent under facts valid on every visit to the loop header.
// Includes every finite inner exit. The client must also prove every child
// loop independently, even if the outer relation has no backedges.
// Object-offset projections use the termination property's in-bounds-access
// premise. They never assume that signed arithmetic cannot overflow.
// unsatisfiable answers one query; for a satisfiable one it fills values with
// its model's value of each term of watch, or leaves it empty if one is unknown.
bool ranking(llvm::Loop &loop, const Options &options, encode::Encoder &enc,
             memory::Memory &mem,
             llvm::function_ref<bool(encode::Term bad, llvm::ArrayRef<encode::Term> watch,
                                     std::vector<llvm::APInt> &values)> unsatisfiable,
             RankingAnalysis *analysis = nullptr);
}
