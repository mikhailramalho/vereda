// abs of a signed char, as llvm.abs.i8 zero-extended, is 128 only for -128.
// The volatile keeps InstCombine from folding the test into c != -128.
// EXPECT: ^VERIFICATION FAILED$
#include <stdlib.h>

extern char __VERIFIER_nondet_char(void);
extern void __VERIFIER_assert(int);

int main(void) {
  signed char c = __VERIFIER_nondet_char();
  volatile int a = abs(c);
  __VERIFIER_assert(a != 128);
  return 0;
}
