// Stage encode: backward closure of potential errors in a scalar transition.
#pragma once
#include "encode/terms.h"

namespace vereda::encode {

// Decision indices 0 and 1 are false and true. Each subsequent node
// selects high or low on an input bit (LSB first in each word).
struct Decision {
  unsigned bit, low, high;
};

struct RegisterImage {
  Term before, after;
  unsigned activeBits;
};

// Return the complement as a proposal only. Untracked inputs are fresh
// at every step. The caller must check the resulting invariant on the
// original program even if these projections reach a fixed point.
std::vector<Decision> backwardInvariant(const Terms &terms, llvm::ArrayRef<RegisterImage> registers,
                                        Term guard, Term error, size_t budget);

} // namespace vereda::encode
