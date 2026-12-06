// RUN: --unwind 12
// RUN: -m32 --unwind 12
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A useful 64-bit unsigned hull near the maximum must not make a later
// wrapping addition behave like mathematical integer addition.
extern int __VERIFIER_nondet_int(void);
extern unsigned long long __VERIFIER_nondet_ulonglong(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);

static unsigned long long number(void) {
  if (__VERIFIER_nondet_int()) {
    unsigned long long a = __VERIFIER_nondet_ulonglong();
    __VERIFIER_assume(a >= 18446744073709551611ULL && a <= 18446744073709551612ULL);
    return a;
  }
  unsigned long long b = __VERIFIER_nondet_ulonglong();
  __VERIFIER_assume(b >= 18446744073709551612ULL && b <= 18446744073709551613ULL);
  return b;
}

int main(void) {
  unsigned long long n = number() + 3;
  __VERIFIER_assert(n == 0 || n >= 18446744073709551614ULL);
}
