// RUN: -m32
// EXPECT: ^VERIFICATION FAILED$
extern long __VERIFIER_nondet_long(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
int main(void) {
  long a = __VERIFIER_nondet_long(), b = __VERIFIER_nondet_long();
  if (__VERIFIER_nondet_long()) {
    __VERIFIER_assume(a < b);
    __VERIFIER_assert(a <= b);
  }
  // The strict relation holds on only one incoming path.
  __VERIFIER_assert(a <= b);
}
