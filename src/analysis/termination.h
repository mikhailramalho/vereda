// Stage analysis: proves that every run of the entry function ends, without
// walking it (issue #38), when no reachable function recurses and each
// loop has a bound from SCEV, a client proof, a guarded search index or
// progress through a finite object (assuming no out-of-bounds access).
// Pure recursion may instead descend in a guarded unsigned argument on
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

// The optional client proves otherwise unbounded loops on the original IR
// or an audited proof copy. CFG and SCEV analyses are shared for each visit;
// the callback must not change the IR. The final argument requests a fresh
// client analysis cache when a new set of analyses is constructed.
// Analysis never depends on symbolic terms.
Termination termination(llvm::Function &entry,
    llvm::function_ref<bool(llvm::Loop &, llvm::DominatorTree &, llvm::LoopInfo &,
                            Loops &, bool)> proveLoop = {});

} // namespace vereda::analysis
