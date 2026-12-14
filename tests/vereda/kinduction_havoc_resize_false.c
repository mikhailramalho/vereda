// RUN: -m32 --k-induction --max-k-step 12 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 12 --no-summarize-array-loops
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: Inductive step unavailable
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// Growth copies the prefix and updates the live pointer only on success.
#include <stdlib.h>
extern void __VERIFIER_assert(int);

int main(void) {
  unsigned *x = calloc(1, sizeof *x);
  if (!x) return 0;
  for (unsigned i = 0; i < 8; ++i) {
    unsigned *p = realloc(x, (i + 2) * sizeof *p);
    if (!p) break;
    x = p;
    if (*x < 5) ++*x;
    __VERIFIER_assert(*x <= 4);
  }
  free(x);
}
