// RUN: -m32 --unwind 1
// RUN: -m64 --unwind 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern long __VERIFIER_nondet_long(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
volatile long sink;

int main(void) {
  long a = __VERIFIER_nondet_long(), b = __VERIFIER_nondet_long(), r;
  __VERIFIER_assume(a <= b);
  __VERIFIER_assume((unsigned long)a <= (unsigned long)b);
  // Both orders agree, including equality. Either difference fits.
  int overflow = __builtin_sub_overflow(a, b, &r);
  sink = r;
  __VERIFIER_assert(!overflow);

  long x = __VERIFIER_nondet_long(), y = __VERIFIER_nondet_long();
  __VERIFIER_assume(x < y);
  __VERIFIER_assume((unsigned long)x > (unsigned long)y);
  // Opposite signs. Addition fits and the operands are distinct.
  overflow = __builtin_add_overflow(x, y, &r);
  sink = r;
  __VERIFIER_assert(!overflow);
  __VERIFIER_assert(x != y);
  return 0;
}
