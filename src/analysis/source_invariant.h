// Stage analysis: translate a checked header candidate to a C source predicate.
#pragma once
#include "analysis/candidates.h"
#include "ir/debug.h"
#include <optional>

namespace vereda::analysis {
// No expression when debug information cannot name the header state exactly.
std::optional<std::pair<ir::SourceLoc, std::string>> sourceInvariant(
    const Candidate &candidate, llvm::StringRef declarations = {});
}
