// RUN: -m32 --k-induction --max-k-step 12 --no-summarize-array-loops --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --invalid-free-check --prune-const-writes
// RUN: -m64 --k-induction --max-k-step 12 --no-summarize-array-loops --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --invalid-free-check --prune-const-writes
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: Inductive step unavailable
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// A later release cannot revive a dead pointer.
#include <stdlib.h>

int main(void) {
  unsigned *p = 0;
  for (unsigned i = 0; i < 8; ++i) {
    unsigned *next = malloc(sizeof *next);
    if (!next) break;
    free(p);
    if (i == 5 && 1) free(p);
    p = next;
  }
  free(p);
}
