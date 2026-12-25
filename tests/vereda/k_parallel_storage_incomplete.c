// RUN: -m32 --property unreach-call --incremental-bmc --k-induction-parallel --max-k-step 8 --folded-term-budget 1 --no-scalar-reachability
// RUN: -m64 --property unreach-call --incremental-bmc --k-induction-parallel --max-k-step 8 --folded-term-budget 1 --no-scalar-reachability
// EXPECT: ^VERIFICATION UNKNOWN: no verdict up to bound 8$

#include "k_parallel_storage.h"

int main(void) {
  if (checksum() != 0u)
    reach_error();
}
