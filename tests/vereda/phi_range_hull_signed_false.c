// RUN: --unwind 12
// RUN: -m32 --unwind 12
// EXPECT: ^VERIFICATION FAILED$
// A crossing-zero interval must retain its negative executions.
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
extern void reach_error(void);

static int number(void) {
  if (__VERIFIER_nondet_int()) {
    int a = __VERIFIER_nondet_int();
    __VERIFIER_assume(a >= -3 && a <= 2);
    return a;
  }
  int b = __VERIFIER_nondet_int();
  __VERIFIER_assume(b >= -2 && b <= 4);
  return b;
}

int main(void) {
  if (number() == -3)
    reach_error();
}
