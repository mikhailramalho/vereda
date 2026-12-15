// Stage analysis: translate a checked header candidate to a C source predicate.
#pragma once
#include "analysis/candidates.h"
#include "ir/debug.h"
#include <optional>
#include <llvm/IR/ValueHandle.h>

namespace llvm { class Loop; class DominatorTree; }

namespace vereda::analysis {
// Independent modular proofs made before optimisation. WeakVH retains only
// block identity, becomes null on deletion, and never follows replacement.
// No erased scalar Value is retained or supplied to the inductive step.
struct CheckedSourceCongruence {
  llvm::WeakVH header;
  ir::SourceLoc location;
  std::string expression;
};
std::vector<CheckedSourceCongruence> checkedSourceCongruences(llvm::Module &module);

// Integer predicates and exact pointer sets over named static objects.
// No expression when debug information cannot name the header state exactly.
std::optional<std::pair<ir::SourceLoc, std::string>> sourceInvariant(
    const Candidate &candidate, llvm::StringRef declarations = {},
    const ir::WitnessBits *bits = nullptr);

HeaderRanges witnessInputs(llvm::Loop &loop, const llvm::DominatorTree &dt);

// Source-expressible conjectures for a proof with no scalar candidates.
std::vector<Candidate> witnessCandidates(const llvm::BasicBlock &header, const HeaderRanges &ranges);

// Consequences at a later loop of checked, reachable header predicates.
// Only for source export, never additional hypotheses for the step.
std::vector<Candidate> carriedInvariants(llvm::ArrayRef<const Candidate *> checked);
}
