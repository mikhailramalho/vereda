// Stage analysis: translate a checked header candidate to a C source predicate.
#pragma once
#include "analysis/candidates.h"
#include "ir/debug.h"
#include <optional>

namespace vereda::analysis {
// No expression when debug information cannot name the header state exactly.
std::optional<std::pair<ir::SourceLoc, std::string>> sourceInvariant(
    const Candidate &candidate, llvm::StringRef declarations = {},
    const ir::WitnessBits *bits = nullptr);

// Consequences at a later loop of checked, reachable header predicates.
// Only for source export, never additional hypotheses for the step.
std::vector<Candidate> carriedInvariants(llvm::ArrayRef<const Candidate *> checked);
}
