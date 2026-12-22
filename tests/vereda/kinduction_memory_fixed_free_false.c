// RUN: -m32 --k-induction --max-k-step 5 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --invalid-free-check --prune-const-writes
// RUN: -m64 --k-induction --max-k-step 5 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --invalid-free-check --prune-const-writes
// RUN: -m32 --property-file %S/properties/valid-memsafety.prp --k-induction --max-k-step 5
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp --k-induction --max-k-step 5
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED CHECK: (?:invalid-pointer-freed|free-non-dynamic-memory|free-non-zero-offset|invalidated-dynamic-object-freed)
// EXPECT: invalidated dynamic object freed
// EXPECT-NOT: Proved by k-induction
// The object is already dead on entry to the loop. Keep that fact on exit.
#include <stdlib.h>
int main(void) {
  unsigned *p = calloc(4, sizeof *p);
  if (!p) return 0;
  free(p);
  unsigned i = 0;
  do {
    ++i;
  } while (i * i != 25);
  free(p);
}
