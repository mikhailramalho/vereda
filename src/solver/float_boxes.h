// Stage solver: refutes claims over floating-point inputs by interval
// arithmetic, halving the ranges of the inputs until every box is refuted.
#pragma once
#include <camada/camada.h>
#include <llvm/ADT/ArrayRef.h>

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
// assertions, up to the first that is not refuted.
BoxResult refuteByBoxes(camada::SMTSolver &s, llvm::ArrayRef<camada::SMTExprRef> claims);

} // namespace vereda::solver
