// RUN: -m32 --property unreach-call --incremental-bmc --k-induction-parallel --max-k-step 512 --folded-term-budget 1 --no-scalar-reachability
// RUN: -m64 --property unreach-call --incremental-bmc --k-induction-parallel --max-k-step 512 --folded-term-budget 1 --no-scalar-reachability
// EXPECT: ^VERIFICATION SUCCESSFUL$

#include "k_parallel_storage.h"

int main(void) {
  if (checksum() != 3122772864u)
    reach_error();
}
