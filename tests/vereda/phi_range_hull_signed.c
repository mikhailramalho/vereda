// RUN: --unwind 12
// RUN: -m32 --unwind 12
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The signed interval crosses zero, so its unsigned hull is the full width.
// Skipping that hull must preserve both negative and positive executions.
extern int __VERIFIER_nondet_int(void);
extern long long __VERIFIER_nondet_longlong(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);

static long long number(void) {
  if (__VERIFIER_nondet_int()) {
    long long a = __VERIFIER_nondet_longlong();
    __VERIFIER_assume(a >= -3 && a <= 2);
    return a;
  }
  long long b = __VERIFIER_nondet_longlong();
  __VERIFIER_assume(b >= -2 && b <= 4);
  return b;
}

int main(void) {
  long long n = number();
  __VERIFIER_assert(n >= -3 && n <= 4);
}
