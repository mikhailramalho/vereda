// Stage analysis: checked recurrences, bounds and congruences for loop-header
// phis and scalar globals updated in the loop or its direct callees.
// Affine header phis are those that SCEV finds to be add-recurrences of that
// loop. With x = {a,+,s} and y = {c,+,t}, t*x - s*y equals t*a - s*c at every
// visit of the header, exactly in wrapping arithmetic, whatever the iteration.
// Each recurrence is related to the header's first recurrence of its width.
// A global with an even stride keeps its low bits, proposed as an affine
// equality, also when a callee's loop steps it. Constant updates through
// conditional merges propose unsigned remainders using their gcd and the
// constant moduli used in the loop. Candidates only (candidates.h).
// With additional set, also propose decreasing-accumulator distances,
// guarded signed-counter exit bounds and widened unsigned count bounds.
// Otherwise propose phi equalities and observed residues of scalar globals
// for every property.
#pragma once
#include "analysis/candidates.h"
#include <llvm/Analysis/LoopInfo.h>
#include <llvm/IR/Function.h>
#include <llvm/IR/Instructions.h>
#include <optional>
#include <vector>

namespace vereda::analysis {

class Andersen;
std::vector<Candidate> recurrenceCandidates(llvm::Function &f, bool additional = false,
                                             Andersen *graph = nullptr,
                                             ModuleAnalyses *shared = nullptr);

// The constant c with phi's next value phi + c on every path through loop,
// through adds and subs of constants, merges and selects; none when paths
// differ or one is not such an update.
std::optional<llvm::APInt> constantStep(llvm::PHINode &phi, llvm::Loop &loop);

// Signed differences from an increasing recurrence's start and header limit.
// Wrapping can refute these proposals; the step must check both obligations.
std::vector<Candidate> recurrenceBoundCandidates(const llvm::BasicBlock &header,
                                                  ModuleAnalyses *shared = nullptr);

} // namespace vereda::analysis
