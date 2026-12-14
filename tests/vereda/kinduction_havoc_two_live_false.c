// RUN: -m32 --k-induction --max-k-step 12 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 12 --no-summarize-array-loops
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: Inductive step unavailable
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// Different generations from one site can both be live.
#include <stdlib.h>
extern void __VERIFIER_assert(int);

int main(void) {
  unsigned *prev = 0;
  for (unsigned i = 0; i < 8; ++i) {
    unsigned *p = malloc(sizeof *p);
    if (!p) break;
    *p = i;
    if (prev && i == 5) __VERIFIER_assert((p != prev) == !1);
    free(prev);
    prev = p;
  }
  free(prev);
}
