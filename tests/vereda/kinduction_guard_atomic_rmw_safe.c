// RUN: -m32 --k-induction --max-k-step 6 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 6 --no-summarize-array-loops
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT-NOT: VERIFICATION FAILED
// The twin of kinduction_guard_atomic_rmw_false. The step refuses an atomic
// destination as an object that may hold pointers, so only the base case
// runs and no bound covers the loop.
#include <stdatomic.h>
extern void __VERIFIER_error(void);
static _Atomic unsigned value;
int main(void) {
  for (unsigned i = 0; i < 100; ++i) {
    unsigned old = atomic_fetch_add_explicit(&value, 1, memory_order_seq_cst);
    if (old == 100) __VERIFIER_error();
  }
}
