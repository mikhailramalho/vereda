// A suffix-only allocation that emits no global layout constraints is rolled
// back between incremental BMC bounds instead of discarding the checkpoint.
// RUN: --no-summarize-array-loops --incremental-bmc --max-k-step 8
// EXPECT: \[PROGRESS\] Resuming main
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdint.h>
#include <stdlib.h>

extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);

int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  __VERIFIER_assume(n < 5);
  unsigned count = 0;
  while (count < n)
    ++count;
  // Exceeds PTRDIFF_MAX: allocate() adds an unallocated object without layout
  // constraints, which incremental BMC rolls back across bounds.
  void *p = malloc(SIZE_MAX);
  __VERIFIER_assert(p == NULL);
  __VERIFIER_assert(count == n);
  return 0;
}
