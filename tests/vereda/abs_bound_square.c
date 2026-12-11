// RUN: -m64 --ub-signed-overflow-check --property no-overflow --unwind 1
// RUN: -m32 --ub-signed-overflow-check --property no-overflow --unwind 1
// RUN: -m64 --property-file %S/properties/no-overflow.prp --unwind 1
// RUN: -m32 --property-file %S/properties/no-overflow.prp --unwind 1
// EXPECT: No overflow check is left after IR preparation|Walk time:.*\(0 checks
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <limits.h>
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);
volatile int sink;
int main(void) {
  int x = __VERIFIER_nondet_int();
  if (x > INT_MIN && abs(x) < 46341)
    sink = x * x;
}
