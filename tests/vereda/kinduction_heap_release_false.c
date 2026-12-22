// RUN: -m32 --incremental-bmc --k-induction --max-k-step 8 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --invalid-free-check --prune-const-writes
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 8 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --invalid-free-check --prune-const-writes
// EXPECT: invalidated dynamic object freed
// EXPECT: ^VERIFICATION FAILED$
#include <stdlib.h>
int main(void) {
  int *previous = 0;
  for (unsigned i = 0; i < 5; ++i) {
    int *p = malloc(sizeof *p);
    if (!p) break;
    free(previous);
    if (i == 3) free(previous);
    previous = p;
  }
  free(previous);
}
