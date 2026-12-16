// RUN: -m32 --unwind 1 --multi-property
// RUN: -m64 --unwind 1 --multi-property
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^  FAILED +\[main\.assertion\.1\]
// EXPECT: ^  FAILED +\[main\.assertion\.2\]
extern unsigned long __VERIFIER_nondet_ulong(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
volatile unsigned long sink;
int main(void) {
  unsigned long a = __VERIFIER_nondet_ulong(), b = __VERIFIER_nondet_ulong(), r;
  // The inclusive reverse admits both ULONG_MAX and a carry.
  __VERIFIER_assume(~b <= a);
  int overflow = __builtin_add_overflow(a, b, &r);
  sink = r;
  __VERIFIER_assert(!overflow);
  __VERIFIER_assert(overflow);
}
