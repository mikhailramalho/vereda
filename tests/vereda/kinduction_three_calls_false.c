// Only the third call can overflow, on its fifth iteration.
// RUN: -m32 --property-file %S/properties/no-overflow.prp --incremental-bmc --k-induction --max-k-step 7
// RUN: -m64 --property-file %S/properties/no-overflow.prp --incremental-bmc --k-induction --max-k-step 7
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
#include <limits.h>
extern int __VERIFIER_nondet_int(void);
static void count(int counter) {
  unsigned i = 0;
  while (__VERIFIER_nondet_int() && i < 10) {
    ++counter;
    ++i;
  }
}
int main(void) {
  count(1);
  count(2);
  count(INT_MAX - 4);
}
