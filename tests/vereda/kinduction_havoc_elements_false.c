// RUN: -m32 --k-induction --max-k-step 9
// RUN: -m64 --k-induction --max-k-step 9
// EXPECT: ^VERIFICATION FAILED$
// The step havocs an aligned prefix and preserves the last element.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int main(void) {
  unsigned a[1024] = {0};
  unsigned other[1024] = {0};
  a[1023] = 22;
  other[0] = 33;
  for (unsigned i = 0; i < 1023; ++i) {
    a[i] = __VERIFIER_nondet_uint();
    __VERIFIER_assert(a[1023] == 22 && other[0] == 33);
    if (i != 0)
      __VERIFIER_assert(a[i - 1] != 0x12345678u);
  }
  __VERIFIER_assert(a[1023] == 22 && other[0] == 33);
  return 0;
}
