// Stage analysis: preserved differences between same-width loop-header phis.
// These are candidates checked by the inductive step, including symbolic starts.
#pragma once
#include "analysis/candidates.h"
#include <llvm/IR/Function.h>

namespace vereda::analysis {
std::vector<Candidate> differenceCandidates(llvm::Function &f);
} // namespace vereda::analysis
