// Stage analysis: Karr affine hull candidates over integer loop-header phis and fixed global cells.
#pragma once
#include "analysis/candidates.h"
#include <cstddef>
namespace vereda::analysis {
// Recognize the same modular equation despite reordered/repeated terms and
// constant operands, so an existing retained step need not be invalidated.
bool sameAffineEquality(const Candidate &a, const Candidate &b);
struct AffineStats {
  std::size_t hulls = 0;
  std::size_t coordinates = 0;
};
std::vector<Candidate> affineCandidates(const llvm::Function &entry,
                                        CandidateCallOptions calls = {},
                                        AffineStats *stats = nullptr);
} // namespace vereda::analysis
