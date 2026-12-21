// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction
// RUN: -m32 --k-induction --max-k-step 6 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 6 --no-summarize-array-loops
// EXPECT-NOT: VERIFICATION FAILED
// A symbolic exit keeps the base open so safety must pass through the step.
// The load guard is redundant on every reachable prefix, but bounds the
// arbitrary atomic state in the step without assuming a memory invariant.
#include <stdatomic.h>
extern void __VERIFIER_error(void);
extern unsigned __VERIFIER_nondet_uint(void);
static _Atomic unsigned value;
int main(void) {
  unsigned old = 0;
  for (unsigned i = 0; i < 100 && __VERIFIER_nondet_uint(); ++i) {
    if (atomic_load_explicit(&value, memory_order_seq_cst) >= 100) break;
    if (atomic_compare_exchange_strong_explicit(&value, &old, old + 1,
                                           memory_order_seq_cst, memory_order_seq_cst))
      ++old;
    if (old == 101) __VERIFIER_error();
  }
}
