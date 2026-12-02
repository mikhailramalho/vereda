// RUN: --unwind 9 --overflow-check
// EXPECT: ^VERIFICATION FAILED$
// As ite_range_overflow, one more: x + (INT_MAX - 299) overflows when x is
// 300, so the check must not fold.
extern unsigned char __VERIFIER_nondet_uchar(void);
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int x = 0;
  for (int i = 0; i < 8; i++) {
    if (__VERIFIER_nondet_int())
      x = __VERIFIER_nondet_uchar();
    else if (__VERIFIER_nondet_int())
      x = 300;
  }
  return x + 2147483348;
}
