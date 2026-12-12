// RUN: -m32 --k-induction --max-k-step 6
// RUN: -m64 --k-induction --max-k-step 6
// RUN: -m32 --k-induction --max-k-step 6 --multi-property
// RUN: -m64 --k-induction --max-k-step 6 --multi-property
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED +\[loop\.assertion\.1\]
// EXPECT: Properties: 1 checked, 0 passed, 1 failed, 0 not checked
// EXPECT-NOT: \[loop\.assertion\.2\]
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);

// The first copy holds. Only the second copy can violate the source check.
void loop(unsigned limit) {
  unsigned n = __VERIFIER_nondet_uint();
  __VERIFIER_assume(n <= 3);
  unsigned i = 0;
  while (i < n) {
    ++i;
    __VERIFIER_assert(i <= limit);
  }
}
int main(void) {
  loop(3);
  loop(2);
  return 0;
}
