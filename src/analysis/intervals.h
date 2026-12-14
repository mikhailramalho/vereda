// Stage analysis: integer intervals of loop-header phis and scalar globals, by abstract
// interpretation from the program entry over wrapped intervals (llvm::ConstantRange),
// with widening and narrowing at loop headers. Arithmetic wraps as the
// walker's does; nothing assumes the absence of overflow. The intervals are
// only candidates (candidates.h). A separate scan of constant assignments
// proposes unions of ranges to retain holes lost at interval joins.
#pragma once
#include "analysis/candidates.h"
#include <llvm/IR/Function.h>
#include <vector>

namespace vereda::analysis {

// Whole-cell constant vocabulary through selects and phis. Empty if a
// value is unknown. The caller first checks for whole, unescaped accesses.
llvm::SmallVector<llvm::ConstantRange, 1> literalDomain(const llvm::GlobalVariable &cell);

// Candidates at reachable loop headers from shared function summaries. The
// entry starts with global initializers; callees receive arguments and cells.
// Function inputs join call sites and widen on growth. Recursive calls read
// the callee's current summary, repeated until no summary changes;
// unsupported calls forget effects. Report whether they discarded cell
// information when a caller wants to propose preserved cells separately.
std::vector<Candidate> intervalCandidates(const llvm::Function &f,
                                          CandidateCallOptions calls = {},
                                          bool *forgotGlobals = nullptr);

} // namespace vereda::analysis
