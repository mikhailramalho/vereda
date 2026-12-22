// RUN: --unwind 3
// RUN: --unwind 3 -DALIAS
// RUN: --unwind 3 -DNOT_BARE
// RUN: --unwind 3 -DLEAK --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --memory-cleanup-check --prune-const-writes
// EXPECT: ^VERIFICATION FAILED$

// A failure that does something before exiting stays possible: a
// dereference before the test, one through another pointer to where the
// result went, an assertion on the failure side, or the leak of an earlier
// allocation where memcleanup checks exit.
#include <stdlib.h>

extern void __VERIFIER_assert(int);
struct box { int *f; } a, *q = &a, *r = &a;

int main(void) {
#if defined(LEAK)
  int *old = malloc(sizeof(int));
  if (!old)
    exit(1);
#endif
  int *n = malloc(sizeof(int));
#if defined(ALIAS)
  q->f = n;
  *r->f = 1;
#elif !defined(NOT_BARE) && !defined(LEAK)
  *n = 1;
#endif
  if (!n) {
#if defined(NOT_BARE)
    __VERIFIER_assert(0);
#endif
    exit(1);
  }
#if defined(LEAK)
  free(old);
#endif
  free(n);
  return 0;
}
