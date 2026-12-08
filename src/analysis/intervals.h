// Stage analysis: integer intervals of loop-header phis and scalar globals, by abstract
// interpretation of one function over wrapped intervals (llvm::ConstantRange),
// with widening and narrowing at loop headers. Arithmetic wraps as the
// walker's does; nothing assumes the absence of overflow. The intervals are
// only candidates (candidates.h).
#pragma once
#include "analysis/candidates.h"
#include <llvm/IR/Function.h>
#include <vector>

namespace vereda::analysis {

// Candidates for integer phis and non-escaping integer global cells at f's
// loop headers, where their interval is neither full nor empty. Only main
// starts with global initializers; other functions start with unknown cells.
std::vector<Candidate> intervalCandidates(const llvm::Function &f);

} // namespace vereda::analysis
