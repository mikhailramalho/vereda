// RUN: -m32 --unwind 1 --multi-property
// RUN: -m64 --unwind 1 --multi-property
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^  FAILED +\[main\.assertion\.1\]
// EXPECT: ^  FAILED +\[main\.assertion\.2\]
extern long __VERIFIER_nondet_long(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
volatile long sink;

int main(void) {
  long a = __VERIFIER_nondet_long(), b = __VERIFIER_nondet_long(), r;
  __VERIFIER_assume(a <= b);
  __VERIFIER_assume((unsigned long)a >= (unsigned long)b);
  // LONG_MIN - 1 underflows.
  int overflow = __builtin_sub_overflow(a, b, &r);
  sink = r;
  __VERIFIER_assert(!overflow);

  long x = __VERIFIER_nondet_long(), y = __VERIFIER_nondet_long();
  __VERIFIER_assume(x < y);
  __VERIFIER_assume((unsigned long)x < (unsigned long)y);
  // 1 + LONG_MAX overflows.
  overflow = __builtin_add_overflow(x, y, &r);
  sink = r;
  __VERIFIER_assert(!overflow);
  return 0;
}
