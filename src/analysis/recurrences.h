// Stage analysis: checked recurrences, bounds and congruences for loop-header
// phis and scalar globals updated in the loop or its direct callees.
// Affine header phis are those that SCEV finds to be add-recurrences of that
// loop. With x = {a,+,s} and y = {c,+,t}, t*x - s*y equals t*a - s*c at every
// visit of the header, exactly in wrapping arithmetic, whatever the iteration.
// Each recurrence is related to the header's first recurrence of its width.
// Even strides also propose wrapping congruences as affine equalities. Constant
// updates through conditional merges propose unsigned remainders using their
// gcd and the constant moduli used in the loop. Candidates only (candidates.h).
// With additional set, also propose decreasing-accumulator distances and
// guarded signed-counter exit bounds; otherwise return the phi equalities.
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
