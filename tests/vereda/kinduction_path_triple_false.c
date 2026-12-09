// RUN: -m32 --k-induction --max-k-step 3
// RUN: -m64 --k-induction --max-k-step 3
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// Each branch carries a different counter. The exit assertion needs their
// joint header invariant, including the entry values. A nondeterministic
// trip count also gives a short counterexample when a branch is wrong.
// The third path breaks the equality and must enter the delta matrix.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int main(void) {
  unsigned start = __VERIFIER_nondet_uint();
  unsigned a = start, b = 0, i = 0;
  unsigned limit = __VERIFIER_nondet_uint() & 1023;
  while (i < limit) {
    if (__VERIFIER_nondet_uint() & 1) {
      a += 1;
      b += 2;
    } else if (__VERIFIER_nondet_uint() & 1) {
      a += 2;
      b += 1;
    } else {
      a += 2;
      b += 2;
    }
    ++i;
  }
  __VERIFIER_assert(a + b == start + 3 * i);
  return 0;
}
