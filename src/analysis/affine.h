// Stage analysis: Karr affine hull candidates over integer loop-header phis.
#pragma once
#include "analysis/candidates.h"
namespace vereda::analysis {
// Recognize the same modular equation despite reordered/repeated terms and
// constant operands, so an existing retained step need not be invalidated.
bool sameAffineEquality(const Candidate &a, const Candidate &b);
std::vector<Candidate> affineCandidates(const llvm::Function &entry,
                                        CandidateCallOptions calls = {});
} // namespace vereda::analysis
