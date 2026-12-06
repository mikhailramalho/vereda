// RUN: -m64 --ub-signed-overflow-check --property no-overflow --unwind 1
// RUN: -m32 --ub-signed-overflow-check --property no-overflow --unwind 1
// RUN: -m64 -DOVER_THRESHOLD --ub-signed-overflow-check --property no-overflow --unwind 1
// RUN: -m32 -DOVER_THRESHOLD --ub-signed-overflow-check --property no-overflow --unwind 1
// EXPECT: ^VERIFICATION FAILED$
#include <limits.h>
extern int __VERIFIER_nondet_int(void);
volatile int sink;
int main(void) {
  int x = __VERIFIER_nondet_int();
  // Unsigned negation deliberately preserves the wrapped INT_MIN value.
  int magnitude = x < 0 ? (int)(0u - (unsigned)x) : x;
#ifdef OVER_THRESHOLD
  if (x > INT_MIN && magnitude <= 46341)
#else
  if (magnitude < 46341)
#endif
    sink = x * x;
}
