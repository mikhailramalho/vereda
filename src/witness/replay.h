// Stage witness: model-ordered trace traversal shared by diagnostics and witnesses.
#pragma once
#include "checks/checks.h"
#include "solver/model.h"
#include "walker/trace.h"
#include <llvm/ADT/STLFunctionalExtras.h>

namespace vereda::witness {

struct ReplayVisitor {
  // Claim selection and diagnostics use the model's representative visit.
  // A witness also needs the preceding calls that bind its input values.
  enum Kind { FirstViolation, States, Witness, ScalarBarrier } kind;
  llvm::function_ref<void(const walker::Step &)> visit = {};
  llvm::function_ref<void(const walker::Step &)> beginSummary = {};
  llvm::function_ref<void(const walker::Step &)> skippedBranch = {};
  llvm::function_ref<void(const walker::Step &, llvm::StringRef)> omit = {};
};

struct ReplayResult {
  const walker::Step *target = nullptr;
  const walker::Step *barrier = nullptr;
};

// Results point into the original trace. A visitor can also receive a
// temporary step instantiated at a concrete summary index.
ReplayResult replayTrace(solver::Model &model, const walker::Trace &trace,
                         const checks::Checks &checks, size_t violated,
                         ReplayVisitor visitor);

} // namespace vereda::witness
