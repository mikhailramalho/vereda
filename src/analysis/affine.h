// Stage analysis: Karr affine hull candidates over integer loop-header phis and fixed memory cells.
#pragma once
#include "analysis/candidates.h"
#include <cstddef>
#include <llvm/ADT/STLFunctionalExtras.h>
namespace vereda::analysis {
// Recognize the same modular equation despite reordered/repeated terms and
// constant operands, so an existing retained step need not be invalidated.
bool sameAffineEquality(const Candidate &a, const Candidate &b);
// x - y equals a constant or a sum of loop parameters, for two header phis.
bool isDifference(const Candidate &c);
// Refine sparse affine equations using sampled successors.
// Every surviving equation still needs the ordinary induction checks.
std::vector<Candidate> sampledAffineCandidates(
    const llvm::BasicBlock &header, const CandidateValues &entry,
    llvm::ArrayRef<CandidateValues> failures,
    llvm::function_ref<bool(llvm::ArrayRef<Candidate>, CandidateValues &)> successor);

struct AffineStats {
  std::size_t hulls = 0;
  std::size_t coordinates = 0;
};
std::vector<Candidate> affineCandidates(const llvm::Function &entry,
                                        CandidateCallOptions calls = {},
                                        AffineStats *stats = nullptr,
                                        ModuleAnalyses *shared = nullptr);
} // namespace vereda::analysis
