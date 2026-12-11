// Stage analysis: proves that every run of the entry function ends, without
// walking it (issue #38), when no function it reaches recurses and SCEV
// bounds the iterations of every loop in each one, a client proves the loop,
// or the loop walks an object with a fixed step, assuming no out-of-bounds
// access. Pure recursion may instead descend in a guarded unsigned argument on
// every call cycle. The IR comes from ir
// with the poison flags, attributes and metadata stripped, so SCEV counts as
// the walker computes, with wrap-around; docs/survey/2026-11-27-termination-scev.md
// gives the argument.
#pragma once
#include <llvm/IR/Function.h>
#include <llvm/Analysis/LoopInfo.h>
#include <llvm/ADT/STLFunctionalExtras.h>
#include <string>

namespace vereda::analysis {

class Loops;

struct Termination {
  // Why the per-loop proofs do not show every run ends; empty on success.
  std::string unbounded;
  // Why a walk cannot show it either, as code runs that the walk does not
  // see (a callback from a bodyless function, a constructor, inline
  // assembly); empty when the walk sees every loop and call.
  std::string unseen;
  // A successful proof used an argument rank to remove pure recursive calls.
  bool recursiveDescent = false;
};

// The optional client proves an otherwise unbounded loop on the original IR.
// Its CFG and SCEV analyses are shared with the client for this function visit;
// the callback must not change the IR. Analysis never depends on symbolic terms.
Termination termination(llvm::Function &entry,
    llvm::function_ref<bool(llvm::Loop &, llvm::DominatorTree &, llvm::LoopInfo &,
                            Loops &)> proveLoop = {});

} // namespace vereda::analysis
