// RUN: -m32 --k-induction --max-k-step 6 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 6 --no-summarize-array-loops
// A symbolic exit keeps the first base bound open so induction must exercise
// the guard before the scheduled base reaches the error.
// EXPECT: Inductive step
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The CAS destination and its expected value must vary independently at havoc.
extern unsigned __VERIFIER_nondet_uint(void);
#include <stdatomic.h>
extern void __VERIFIER_error(void);
static _Atomic unsigned value;
int main(void) {
  unsigned old = 0;
  for (unsigned i = 0; i < 100 && __VERIFIER_nondet_uint(); ++i) {
    if (atomic_compare_exchange_strong_explicit(&value, &old, old + 1,
                                           memory_order_seq_cst, memory_order_seq_cst))
      ++old;
    if (old == 6) __VERIFIER_error();
  }
}
