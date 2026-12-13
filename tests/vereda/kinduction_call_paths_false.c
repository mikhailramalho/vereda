// The twin of kinduction_call_paths_safe: the third call through wrapper
// starts eight below INT_MAX, so only that call path's step fails and the
// base case reaches the overflow.
// RUN: -m32 --property-file %S/properties/no-overflow.prp --incremental-bmc --k-induction --max-k-step 12
// RUN: -m64 --property-file %S/properties/no-overflow.prp --incremental-bmc --k-induction --max-k-step 12
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
#include <limits.h>
extern int __VERIFIER_nondet_int(void);
static void count(int counter) {
  unsigned i = 0;
  while (__VERIFIER_nondet_int() && i < 8) {
    counter = counter + 1;
    ++i;
  }
}
static void wrapper(int counter) { count(counter); }
int main(void) {
  wrapper(1);
  wrapper(2);
  wrapper(INT_MAX - 7);
  count(4);
}
