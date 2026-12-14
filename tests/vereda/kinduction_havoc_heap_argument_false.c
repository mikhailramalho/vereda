// RUN: -m32 --k-induction --max-k-step 12 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 12 --no-summarize-array-loops
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: Inductive step unavailable
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The formal names an entry allocation.
#include <stdlib.h>
extern void __VERIFIER_assert(int);
static void bump(unsigned *p) { if (*p < 5) ++*p; }
int main(void) {
  unsigned *p = calloc(1, sizeof *p);
  if (!p) return 0;
  for (unsigned i = 0; i < 8; ++i) {
    bump(p);
    __VERIFIER_assert(*p <= 4);
  }
  free(p);
}
