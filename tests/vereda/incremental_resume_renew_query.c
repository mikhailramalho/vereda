// The first bound leaves an UNSAT safety query on the nonincremental solver.
// Renew before resuming: single(length) must not mistake that stale UNSAT for
// a proof that the later memset has zero length (or an infeasible path).
// RUN: -m32 --incremental-bmc --fresh-solver --k-step 1 --max-k-step 3 --no-summarize-array-loops
// RUN: -m64 --incremental-bmc --fresh-solver --k-step 1 --max-k-step 3 --no-summarize-array-loops
// RUN: -m32 --incremental-bmc --k-step 1 --max-k-step 3 --no-summarize-array-loops
// RUN: -m64 --incremental-bmc --k-step 1 --max-k-step 3 --no-summarize-array-loops
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Checking bound k = 2
// EXPECT: Resuming main
#include <string.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
unsigned char buf[4];
int main(void) {
  unsigned x = __VERIFIER_nondet_uint() & 15;
  size_t n = 3 + (__VERIFIER_nondet_uint() & 1);
  for (unsigned i = 0; i < 2; ++i) {
    if (i == 1) {
      memset((void *)buf, 7, n);
      __VERIFIER_assert(*(volatile unsigned char *)buf == 7);
    }
    __VERIFIER_assert((x * x + x) % 3 != 1);
  }
  return 0;
}
