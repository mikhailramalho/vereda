// Stage analysis: affine equalities and bounds on the integer phis of a loop's
// header that SCEV finds to be add-recurrences of that loop. With x = {a,+,s}
// and y = {c,+,t}, t*x - s*y equals t*a - s*c at every visit of the header,
// exactly in wrapping arithmetic, whatever the iteration. Each phi is related
// to the header's first recurrence of its width. Candidates only
// (candidates.h).
#pragma once
#include "analysis/candidates.h"
#include <llvm/IR/Function.h>
#include <vector>

namespace vereda::analysis {

std::vector<Candidate> recurrenceCandidates(llvm::Function &f);

// Signed differences from an increasing recurrence's start and header limit.
// Wrapping can refute these proposals; the step must check both obligations.
std::vector<Candidate> recurrenceBoundCandidates(const llvm::BasicBlock &header);

} // namespace vereda::analysis
