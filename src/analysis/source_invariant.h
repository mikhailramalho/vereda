// Stage analysis: translate a checked header candidate to a C source predicate.
#pragma once
#include "analysis/candidates.h"
#include "ir/debug.h"
#include <optional>
#include <llvm/IR/ValueHandle.h>
#include <llvm/Support/JSON.h>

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

// Parse once per export pass, retaining ownership for every candidate lookup.
class WitnessDeclarations {
  std::optional<llvm::json::Value> value;
public:
  WitnessDeclarations() = default;
  explicit WitnessDeclarations(llvm::StringRef text);
  const llvm::json::Array *records() const { return value ? value->getAsArray() : nullptr; }
};

// Integer predicates and exact pointer sets over named static objects.
// No expression when debug information cannot name the header state exactly.
// Optional Clang JSON evidence records CU paths, source names, linkage and types.
std::optional<std::pair<ir::SourceLoc, std::string>> sourceInvariant(
    const Candidate &candidate, const WitnessDeclarations &declarations = {},
    const ir::WitnessBits *bits = nullptr);

// Translate an entire checked bit-clause frame, or decline if any literal
// lacks an exact source spelling. Literals use header-phi order, low bit first.
std::optional<std::pair<ir::SourceLoc, std::string>> sourceBitFrame(
    const llvm::BasicBlock &header, size_t stateBits,
    const std::vector<std::vector<int>> &clauses,
    const WitnessDeclarations &declarations, const ir::WitnessBits &bits);

HeaderRanges witnessInputs(llvm::Loop &loop, const llvm::DominatorTree &dt);

// Source-expressible conjectures for a proof with no scalar candidates.
std::vector<Candidate> witnessCandidates(const llvm::BasicBlock &header, const HeaderRanges &ranges);

// Consequences at a later loop of checked, reachable header predicates.
// Only for source export, never additional hypotheses for the step.
std::vector<Candidate> carriedInvariants(llvm::ArrayRef<const Candidate *> checked);
}
