// Stage analysis: affine equalities and bounds on the integer phis of a loop's
// header, and equalities between them and scalar globals updated in the loop
// or its direct callees. Header phis are those that SCEV finds to be
// add-recurrences of that loop. With x = {a,+,s} and y = {c,+,t}, t*x - s*y
// equals t*a - s*c at every visit of the header, exactly in wrapping
// arithmetic, whatever the iteration. Each recurrence is related to the
// header's first recurrence of its width. Even strides also propose wrapping
// congruences as affine equalities. Candidates only (candidates.h). With
// additional set, return only the new congruences and equalities involving
// globals; otherwise return the phi equalities.
#pragma once
#include "analysis/candidates.h"
#include <llvm/IR/Function.h>
#include <vector>

namespace vereda::analysis {

std::vector<Candidate> recurrenceCandidates(llvm::Function &f, bool additional = false);

// Signed differences from an increasing recurrence's start and header limit.
// Wrapping can refute these proposals; the step must check both obligations.
std::vector<Candidate> recurrenceBoundCandidates(const llvm::BasicBlock &header);

} // namespace vereda::analysis
