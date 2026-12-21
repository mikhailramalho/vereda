// RUN: --incremental-solver
// RUN: -m32 --incremental-solver
// EXPECT: ^VERIFICATION FAILED$
// The joined claim splits over five incoming paths. Each is UNSAT under the
// chain order only, so the lemma the split asserts must not outlive the
// release of the chain order, which rechecks the claim in the free order.
#include <assert.h>
#include <stdint.h>
extern int __VERIFIER_nondet_int(void);
int a, b;
volatile int sink;
int main(void) {
  for (int i = 0; i < 3; i++) {
    if (__VERIFIER_nondet_int()) { sink = 1; goto L; }
    if (__VERIFIER_nondet_int()) { sink = 2; goto L; }
    if (__VERIFIER_nondet_int()) { sink = 3; goto L; }
    if (__VERIFIER_nondet_int()) { sink = 4; goto L; }
    if (__VERIFIER_nondet_int()) { sink = 5; goto L; }
    continue;
  L:;
    int s = __VERIFIER_nondet_int();
    int ok = (s == 99) | (i != 0) | ((uintptr_t)&a < (uintptr_t)&b);
    if (!ok) assert(0);
  }
  return 0;
}
