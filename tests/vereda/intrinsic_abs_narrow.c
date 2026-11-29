// InstCombine narrows abs of a signed char or short to llvm.abs.i8 or i16
// with the least value defined: it wraps to itself, which zero-extended
// gives abs(-128) == 128.
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdlib.h>

extern char __VERIFIER_nondet_char(void);
extern short __VERIFIER_nondet_short(void);
extern void __VERIFIER_assert(int);

int main(void) {
  signed char c = __VERIFIER_nondet_char();
  short s = __VERIFIER_nondet_short();
  int a = abs(c);
  __VERIFIER_assert(a == (c < 0 ? -c : c));
  int b = abs(s);
  __VERIFIER_assert(b == (s < 0 ? -s : s));
  signed char r = (signed char)abs(c);
  __VERIFIER_assert(c == -128 ? r == -128 : r == a);
  return 0;
}
