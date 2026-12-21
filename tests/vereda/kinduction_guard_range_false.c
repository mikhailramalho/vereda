// RUN: -m32 --k-induction --max-k-step 6 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 6 --no-summarize-array-loops
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: Inductive step
// The allocation dominates the loop. Each header must account for the
// integer store through the same invariant pointer.
#include <stdlib.h>
extern void __VERIFIER_error(void);
extern unsigned __VERIFIER_nondet_uint(void);
int main(void) {
  unsigned *p = malloc(sizeof *p);
  if (!p) return 0;
  *p = 0;
  for (unsigned i = 0; i < 100 && __VERIFIER_nondet_uint(); ++i) {
    ++*p;
    if (*p == 6) __VERIFIER_error();
  }
  free(p);
}
