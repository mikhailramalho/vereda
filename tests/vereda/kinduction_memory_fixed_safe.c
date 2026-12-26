// Exercise induction even when the latch exit admits an exact summary.
// RUN: -m32 --property-file %S/properties/valid-memsafety.prp --k-induction --max-k-step 2
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp --k-induction --max-k-step 2
// RUN: -m32 --property-file %S/properties/valid-memcleanup.prp --k-induction --max-k-step 2 --no-summarize-array-loops
// RUN: -m64 --property-file %S/properties/valid-memcleanup.prp --k-induction --max-k-step 2 --no-summarize-array-loops
// RUN: -m32 --property valid-free --k-induction --max-k-step 2 --no-summarize-array-loops
// RUN: -m64 --property valid-free --k-induction --max-k-step 2 --no-summarize-array-loops
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp --k-induction-parallel --max-k-step 2
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The allocation stays live across every header and dies on the loop exit.
#include <stdlib.h>
int main(void) {
  unsigned *p = calloc(4, sizeof *p);
  if (!p) return 0;
  unsigned i = 0;
  do {
    p[i & 3] = i;
    ++i;
  } while (i * i != 25);
  free(p);
}
