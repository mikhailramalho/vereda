// RUN: -m32 --k-induction --max-k-step 6 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 6 --no-summarize-array-loops
// Keep the bound at the first error. A larger folding budget lets the
// base walk find it before the inductive step exercises this guard.
// EXPECT: Inductive step
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The arbitrary iteration must forget the global value written by the body.
#include <stdatomic.h>
extern void __VERIFIER_error(void);
static _Atomic unsigned value;
int main(void) {
  for (unsigned i = 0; i < 100; ++i) {
    unsigned old = atomic_fetch_add_explicit(&value, 1, memory_order_seq_cst);
    if (old == 5) __VERIFIER_error();
  }
}
