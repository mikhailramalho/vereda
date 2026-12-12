// RUN: -m32 --k-induction --max-k-step 6 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 6 --no-summarize-array-loops
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT-NOT: VERIFICATION FAILED
// The twin of kinduction_guard_cmpxchg_false. The step refuses an atomic
// destination as an object that may hold pointers, so only the base case
// runs and no bound covers the loop.
#include <stdatomic.h>
extern void __VERIFIER_error(void);
static _Atomic unsigned value;
int main(void) {
  unsigned old = 0;
  for (unsigned i = 0; i < 100; ++i) {
    if (atomic_compare_exchange_strong_explicit(&value, &old, old + 1,
                                           memory_order_seq_cst, memory_order_seq_cst))
      ++old;
    if (old == 101) __VERIFIER_error();
  }
}
