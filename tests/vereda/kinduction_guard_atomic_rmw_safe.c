// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by base case \(complete unwinding\)
// RUN: -m32 --k-induction --max-k-step 6 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 6 --no-summarize-array-loops
// EXPECT-NOT: VERIFICATION FAILED
// An arbitrary initial atomic value prevents an inductive proof. The
// complete base walk starts at zero and proves safety.
#include <stdatomic.h>
extern void __VERIFIER_error(void);
static _Atomic unsigned value;
int main(void) {
  for (unsigned i = 0; i < 100; ++i) {
    unsigned old = atomic_fetch_add_explicit(&value, 1, memory_order_seq_cst);
    if (old == 100) __VERIFIER_error();
  }
}
