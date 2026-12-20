// RUN: -m32 --k-induction --max-k-step 6 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 6 --no-summarize-array-loops
// A symbolic exit keeps the first base bound open so induction must exercise
// the guard before the scheduled base reaches the error.
// EXPECT: Inductive step
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The arbitrary iteration must forget the global value written by the body.
extern unsigned __VERIFIER_nondet_uint(void);
#include <stdatomic.h>
extern void __VERIFIER_error(void);
static _Atomic unsigned value;
int main(void) {
  for (unsigned i = 0; i < 100 && __VERIFIER_nondet_uint(); ++i) {
    unsigned old = atomic_fetch_add_explicit(&value, 1, memory_order_seq_cst);
    if (old == 5) __VERIFIER_error();
  }
}
