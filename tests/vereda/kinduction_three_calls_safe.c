// Each invocation has its own constant input; every invocation must be safe.
// RUN: -m32 --property-file %S/properties/no-overflow.prp --incremental-bmc --k-induction --max-k-step 7
// RUN: -m64 --property-file %S/properties/no-overflow.prp --incremental-bmc --k-induction --max-k-step 7
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction
// EXPECT-NOT: VERIFICATION FAILED
#include <limits.h>
extern int __VERIFIER_nondet_int(void);
static void count(int counter) {
  unsigned i = 0;
  while (__VERIFIER_nondet_int() && i < 10) {
    counter = -counter;
    ++i;
  }
}
int main(void) {
  count(1);
  count(2);
  count(3);
}
