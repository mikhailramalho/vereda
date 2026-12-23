// RUN: --unwind 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// clang lowers these builtins to llvm.{u,s}{add,sub}.sat.
extern unsigned char __VERIFIER_nondet_uchar(void);
extern signed char __VERIFIER_nondet_char(void);
extern void __VERIFIER_assert(int);
int main(void) {
  unsigned char a = __VERIFIER_nondet_uchar(), b = __VERIFIER_nondet_uchar();
  signed char x = __VERIFIER_nondet_char(), y = __VERIFIER_nondet_char();
  int us = a - b, ua = a + b, ss = x - y, sa = x + y;
  __VERIFIER_assert(__builtin_elementwise_sub_sat(a, b) == (us < 0 ? 0 : us));
  __VERIFIER_assert(__builtin_elementwise_add_sat(a, b) == (ua > 255 ? 255 : ua));
  __VERIFIER_assert(__builtin_elementwise_sub_sat(x, y) == (ss < -128 ? -128 : ss > 127 ? 127 : ss));
  __VERIFIER_assert(__builtin_elementwise_add_sat(x, y) == (sa < -128 ? -128 : sa > 127 ? 127 : sa));
  return 0;
}
