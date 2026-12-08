// RUN: -m32 --k-induction --max-k-step 3
// RUN: -m64 --k-induction --max-k-step 3
// EXPECT: ^VERIFICATION (FAILED|UNKNOWN)
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The arbitrary pre-state must not retain entry liveness when a callee frees.
#include <stdlib.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
void release(int *p) { free(p); }
int main(void) {
  int *p = malloc(8 * sizeof(int));
  if (!p) return 0;
  unsigned iteration = 0;
  while (__VERIFIER_nondet_uint()) {
    unsigned index = __VERIFIER_nondet_uint();
    __VERIFIER_assume(index < 8);
    if (iteration == 100) release(p);
    p[index] = 1;
    ++iteration;
  }
}
