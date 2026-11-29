// RUN: --unwind 9 --overflow-check
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: ^\[INFO\] Walk time: .*\(0 checks,
// x is a byte or 300 after each iteration, a chain of ites whose range is
// [0, 300], so x + (INT_MAX - 300) cannot overflow and the check folds.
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
  return x + 2147483347;
}
