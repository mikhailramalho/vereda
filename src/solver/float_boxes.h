// Stage solver: refutes claims over floating-point inputs by interval
// arithmetic, halving the ranges of the inputs until every box is refuted.
#pragma once
#include <camada/camada.h>
#include <llvm/Support/raw_ostream.h>

namespace vereda::solver {

struct BoxResult {
  // Refuted: the claim is false for every input, given what is asserted.
  // Reached: at one input every operation was evaluated exactly and the
  // claim is true there. It is a proposal, never a verdict.
  enum Kind { Refuted, Reached, Opaque, Budget, NoFloat } kind = NoFloat;
  uint64_t boxes = 0, work = 0;
  unsigned inputs = 0;
  size_t nodes = 0;
  std::string reason; // for Opaque, the first operation left unknown
};

// Decides whether claim can hold together with the current assertions.
// Stops with Budget after limit evaluations of a term.
// Handles only Bitwuzla's terms; any other backend gives NoFloat.
BoxResult refuteByBoxes(camada::SMTSolver &s, const camada::SMTExprRef &claim, uint64_t limit);

} // namespace vereda::solver
