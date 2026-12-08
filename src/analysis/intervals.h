// Stage analysis: integer intervals of loop-header phis, by abstract
// interpretation of one function over wrapped intervals (llvm::ConstantRange),
// with widening and narrowing at loop headers. Arithmetic wraps as the
// walker's does; nothing assumes the absence of overflow. The intervals are
// only candidates (candidates.h).
#pragma once
#include "analysis/candidates.h"
#include <llvm/IR/Function.h>
#include <vector>

namespace vereda::analysis {

// For each integer phi of f's loop headers whose interval is neither full
// nor empty, the candidate that it lies in it, in block and phi order.
std::vector<Candidate> intervalCandidates(const llvm::Function &f);

} // namespace vereda::analysis
