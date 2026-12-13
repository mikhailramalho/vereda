// RUN: -m32 --k-induction --max-k-step 12 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 12 --no-summarize-array-loops
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: Inductive step unavailable
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The allocation site is inside a called function.
#include <stdlib.h>
extern void __VERIFIER_assert(int);
static unsigned *make(unsigned v) {
  unsigned *p = malloc(sizeof *p);
  if (p) *p = v;
  return p;
}
int main(void) {
  unsigned x = 0;
  for (unsigned i = 0; i < 8; ++i) {
    unsigned *p = make(x);
    if (!p) return 0;
    if (*p < 5) ++*p;
    x = *p;
    free(p);
    __VERIFIER_assert(x <= 4);
  }
}
