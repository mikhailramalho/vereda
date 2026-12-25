// Stage solver: refutes claims over floating-point inputs by interval
// arithmetic, halving the ranges of the inputs until every box is refuted.
#pragma once
#include <camada/camada.h>
#include <llvm/ADT/ArrayRef.h>
#include <llvm/ADT/STLFunctionalExtras.h>
#include <optional>

namespace vereda::solver {

struct BoxResult {
  // Refuted: no claim is true for any input, given what is asserted.
  // Reached: at one input a claim is true and no assertion is known to
  // exclude it. It is a proposal, never a verdict on the program.
  // Open: neither was found, or the solver is not Bitwuzla.
  enum Kind { Refuted, Reached, Open } kind = Open;
  size_t claim = 0; // where it stopped; the claims before it are refuted
  uint64_t boxes = 0;
  unsigned inputs = 0;
  size_t nodes = 0;
};

// Decides whether each claim in turn can hold together with the current
// assertions, up to the first that is not refuted. The number of boxes is
// polynomial in the size of the formula unless branch is set. When given,
// confirm is called with a claim reached, while the solver holds the point,
// and says whether the claim is satisfiable there. Without an answer the
// point is checked as if confirm were not given.
BoxResult refuteByBoxes(camada::SMTSolver &s, llvm::ArrayRef<camada::SMTExprRef> claims, bool branch,
                        llvm::function_ref<std::optional<bool>(size_t)> confirm = {});

} // namespace vereda::solver
