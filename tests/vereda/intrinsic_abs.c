// abs, labs and llabs, which clang emits as llvm.abs. The least value is
// poison there (undefined in C), so InstCombine may fold on it: leave it out.
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <limits.h>
#include <stdlib.h>

extern int __VERIFIER_nondet_int(void);
extern long __VERIFIER_nondet_long(void);
extern long long __VERIFIER_nondet_longlong(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);

int main(void) {
  int x = __VERIFIER_nondet_int();
  long y = __VERIFIER_nondet_long();
  long long z = __VERIFIER_nondet_longlong();
  __VERIFIER_assume(x != INT_MIN && y != LONG_MIN && z != LLONG_MIN);
  __VERIFIER_assert(abs(x) == (x < 0 ? -x : x));
  __VERIFIER_assert(labs(y) == (y < 0 ? -y : y));
  __VERIFIER_assert(llabs(z) == (z < 0 ? -z : z));
  return 0;
}
