// Stage analysis: proves that every run of the entry function ends, without
// walking it (issue #38), when no function it reaches recurses and SCEV
// bounds the iterations of every loop in each one or a client proves the loop.
// The IR comes from ir
// with the poison flags, attributes and metadata stripped, so SCEV counts as
// the walker computes, with wrap-around; docs/survey/2026-11-27-termination-scev.md
// gives the argument.
#pragma once
#include <llvm/IR/Function.h>
#include <llvm/IR/InstrTypes.h>
#include <llvm/Analysis/LoopInfo.h>
#include <llvm/ADT/STLFunctionalExtras.h>
#include <string>

namespace vereda::analysis {

class Loops;

struct Termination {
  // Why the per-loop proofs do not show every run ends; empty on success.
  std::string unbounded;
  // Why a walk cannot show it either, as code runs that the walk does not
  // see (a constructor, inline assembly); empty when the walk sees every
  // loop and call but those callback names.
  std::string unseen;
  // Why a walk shows it only if it reaches no such call: a bodyless
  // function that may call back into the program; empty when there is none.
  std::string callback;
  // A loop's proof used that its accesses stay inside one object.
  bool leavesObject = false;
};

// Whether c calls a bodyless function that may call one of the program.
bool mayCallBack(const llvm::CallBase &c);

// The optional client proves otherwise unbounded loops on the original IR
// or an audited proof copy. CFG and SCEV analyses are shared for each visit;
// the callback must not change the IR. The final argument requests a fresh
// client analysis cache when a new set of analyses is constructed.
// Analysis never depends on symbolic terms.
Termination termination(llvm::Function &entry,
    llvm::function_ref<bool(llvm::Loop &, llvm::DominatorTree &, llvm::LoopInfo &,
                            Loops &, bool)> proveLoop = {});

} // namespace vereda::analysis
