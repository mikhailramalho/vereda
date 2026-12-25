// Exercise induction even when the latch exit admits an exact summary.
// RUN: -m32 --k-induction --max-k-step 2 --memory-leak-check --no-reachable-memory-leak --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 2 --memory-leak-check --no-reachable-memory-leak --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 2 --property-file %S/properties/valid-memsafety.prp
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The caller still holds p when the loop's helper returns.
#include <stdlib.h>
static __attribute__((noinline)) void put(unsigned *p, unsigned i) {
  p[i & 3] = i;
}
int main(void) {
  unsigned *p = calloc(4, sizeof *p);
  if (!p) return 0;
  unsigned i = 0;
  do {
    put(p, i);
    ++i;
  } while (i * i != 25);
  free(p);
}
