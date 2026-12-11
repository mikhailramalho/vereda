// A repeated wrapper gives its one loop call several dynamic entries.
// Separate those paths as well as the direct call from main.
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
static void wrapper(int counter) { count(counter); }
int main(void) {
  wrapper(1);
  wrapper(2);
  wrapper(3);
  count(4);
}
