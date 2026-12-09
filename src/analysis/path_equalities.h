// Stage analysis: affine candidates from the constant per-path deltas of
// integer header phis in flat loops. Every result still needs induction checks.
#pragma once
#include "analysis/candidates.h"

namespace vereda::analysis {
std::vector<Candidate> pathEqualityCandidates(llvm::Function &f);
} // namespace vereda::analysis
