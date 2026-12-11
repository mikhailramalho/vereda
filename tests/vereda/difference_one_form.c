// RUN: -m32 --k-induction --max-k-step 16
// RUN: -m64 --k-induction --max-k-step 16
// EXPECT: Loop invariant candidate %\S+ \+ -1\*%\S+ \+ -1\*0 \+ 5 in \[0,1\)
// EXPECT: Loop invariant candidate %\S+ \+ -1\*%\S+ \+ -1\*0 \+ %\S+ in \[0,1\)
// EXPECT-NOT: Loop invariant candidate %\S+ \+ -1\*%\S+ in \[-5,-4\)
// EXPECT-NOT: Loop invariant candidate %\S+ (\+ -1\*%\S+ )?\+ %\S+( \+ -1\*%\S+)? in \[0,1\)
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The differences and the recurrences tie these counters in other written
// forms (constant starts as terms or folded, terms in another order); each
// equality is proposed once.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int main(void) {
  unsigned b = __VERIFIER_nondet_uint();
  unsigned i = 0, j = 5, k = b;
  while (__VERIFIER_nondet_uint()) {
    ++i;
    ++j;
    ++k;
  }
  __VERIFIER_assert(j - i == 5 && k - i == b);
}
