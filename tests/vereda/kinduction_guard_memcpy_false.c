// RUN: -m32 --k-induction --max-k-step 6 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 6 --no-summarize-array-loops
// A fresh symbolic exit keeps the base open so induction exercises the guard.
// EXPECT: Inductive step
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The destination written through this effect must belong to the havoc plan.
extern void __VERIFIER_error(void);
extern unsigned __VERIFIER_nondet_uint(void);
#include <string.h>
static unsigned value;
static volatile unsigned bytes = sizeof(unsigned);
int main(void) {
  unsigned next = 0;
  for (unsigned i = 0; i < 100 && __VERIFIER_nondet_uint(); ++i) {
    next = value + 1;
    memcpy(&value, &next, bytes);
    if (value == 6) __VERIFIER_error();
  }
}
