// RUN: -m32 --k-induction --max-k-step 12 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 12 --no-summarize-array-loops
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: Inductive step unavailable
// A rejected size leaves the old allocation available.
#include <stdlib.h>
extern void __VERIFIER_assert(int);
static volatile size_t huge = (size_t)-1;
int main(void) {
  unsigned *x = calloc(1, sizeof *x);
  if (!x) return 0;
  for (unsigned i = 0; i < 8; ++i) {
    unsigned *p = realloc(x, huge);
    if (p) { free(p); return 0; }
    if (*x < 5) ++*x;
    __VERIFIER_assert(*x <= 5);
  }
  free(x);
}
