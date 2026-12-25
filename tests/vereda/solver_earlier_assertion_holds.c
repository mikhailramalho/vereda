// The first assertion holds and the second fails. The model of the second
// is the verdict; no further query proves the first, so it is not checked
// (#2662). Under --incremental-solver it is asked first and counts as passed.
// EXPECT: ^Properties: 1 checked, 0 passed, 1 failed, 1 not checked$
// EXPECT: ^VERIFICATION FAILED$
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int main(void) {
  unsigned x = __VERIFIER_nondet_uint();
  if (x * x > 3)
    __VERIFIER_assert(x != 0);
  __VERIFIER_assert(x != 5);
}
