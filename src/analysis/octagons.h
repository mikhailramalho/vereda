// Stage analysis: wrapped octagonal ranges reduced with congruences, projected
// to loop-header claims. Like any other proposal these require both checks.
#pragma once
#include "analysis/candidates.h"

namespace vereda::analysis {

std::vector<Candidate> octagonCandidates(const llvm::Function &entry,
                                         CandidateCallOptions calls = {});

// Filter projections implied by a claim already going through the checks.
bool coversOctagon(const Candidate &prior, const Candidate &proposal);

// Prefer earlier affine coordinates for redundant projections.
bool preferExistingBasis(const Candidate &c, llvm::ArrayRef<Candidate> original,
                         llvm::ArrayRef<Candidate> queued);

} // namespace vereda::analysis
