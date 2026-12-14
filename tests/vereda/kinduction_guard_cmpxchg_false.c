// RUN: -m32 --k-induction --max-k-step 6 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 6 --no-summarize-array-loops
// Keep the bound at the first error. A larger folding budget lets the
// base walk find it before the inductive step exercises this guard.
// EXPECT: Inductive step
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The CAS destination and its expected value must vary independently at havoc.
#include <stdatomic.h>
extern void __VERIFIER_error(void);
static _Atomic unsigned value;
int main(void) {
  unsigned old = 0;
  for (unsigned i = 0; i < 100; ++i) {
    if (atomic_compare_exchange_strong_explicit(&value, &old, old + 1,
                                           memory_order_seq_cst, memory_order_seq_cst))
      ++old;
    if (old == 6) __VERIFIER_error();
  }
}
