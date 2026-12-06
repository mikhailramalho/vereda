// RUN: -m64 --ub-signed-overflow-check --property no-overflow --unwind 1
// RUN: -m32 --ub-signed-overflow-check --property no-overflow --unwind 1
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
