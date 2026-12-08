// RUN: -m32 --k-induction --max-k-step 5
// RUN: -m64 --k-induction --max-k-step 5
// EXPECT: Loop invariant candidate 2\*%\S+ \+ -1\*%\S+ in \[-5,-4\)
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// i = {0,+,1} and j = {5,+,2}, so 2*i - j is -5 at every header, which no
// interval shows; SCEV's recurrences give it as a candidate.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int main(void) {
  unsigned i = 0, j = 5;
  while (__VERIFIER_nondet_uint()) {
    i++;
    j += 2;
  }
  __VERIFIER_assert(j == 2 * i + 5);
}
