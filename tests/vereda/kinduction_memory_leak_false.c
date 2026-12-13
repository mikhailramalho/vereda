// RUN: -m32 --property-file %S/properties/valid-memsafety.prp --k-induction --max-k-step 5
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp --k-induction --max-k-step 5
// RUN: -m32 --property-file %S/properties/valid-memcleanup.prp --k-induction --max-k-step 5
// RUN: -m64 --property-file %S/properties/valid-memcleanup.prp --k-induction --max-k-step 5
// RUN: -m32 --memory-leak-check --k-induction --max-k-step 5
// RUN: -m64 --memory-leak-check --k-induction --max-k-step 5
// RUN: -m32 --memory-leak-check --no-reachable-memory-leak --k-induction --max-k-step 5
// RUN: -m64 --memory-leak-check --no-reachable-memory-leak --k-induction --max-k-step 5
// EXPECT: forgotten memory
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: Proved by k-induction
// Omitting the exit check would prove this program before the fifth store.
#include <stdlib.h>
int main(void) {
  unsigned *p = calloc(4, sizeof *p);
  if (!p) return 0;
  unsigned i = 0;
  do {
    p[i & 3] = i;
    ++i;
  } while (i * i != 25);
}
