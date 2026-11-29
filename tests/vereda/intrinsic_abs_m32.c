// With -m32, labs is llvm.abs.i32 and llabs llvm.abs.i64.
// RUN: -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <limits.h>
#include <stdlib.h>

extern long __VERIFIER_nondet_long(void);
extern long long __VERIFIER_nondet_longlong(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);

int main(void) {
  long y = __VERIFIER_nondet_long();
  long long z = __VERIFIER_nondet_longlong();
  __VERIFIER_assume(y != LONG_MIN);
  __VERIFIER_assert(labs(y) == (y < 0 ? -y : y));
  __VERIFIER_assert(llabs(z) != 5 || z == 5 || z == -5);
  return 0;
}
