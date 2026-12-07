// RUN: -m32 --unsigned-overflow-check
// EXPECT: ^VERIFICATION FAILED$
extern unsigned long __VERIFIER_nondet_ulong(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
int main(void) {
  unsigned long a = __VERIFIER_nondet_ulong(), b = __VERIFIER_nondet_ulong();
  if (__VERIFIER_nondet_ulong()) {
    __VERIFIER_assume(a < b);
    __VERIFIER_assert(a <= b);
  }
  // The strict relation holds on only one incoming path.
  __VERIFIER_assert(a <= b);
}
