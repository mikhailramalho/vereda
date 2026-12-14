// RUN: -m32 --k-induction --max-k-step 12 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 12 --no-summarize-array-loops
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: Inductive step unavailable
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// A stale alias must not regain liveness after a release.
#include <stdlib.h>

int main(void) {
  unsigned *old = 0;
  for (unsigned i = 0; i < 8; ++i) {
    unsigned *p = malloc(sizeof *p);
    if (!p) break;
    *p = i;
    if (old) {
      unsigned *alias = old;
      free(old);
      if (i == 5) *(volatile unsigned *)(1 ? alias : p) = 1;
    }
    old = p;
  }
  free(old);
}
