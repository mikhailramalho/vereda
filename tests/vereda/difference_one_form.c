// RUN: -m32 --k-induction --max-k-step 16
// RUN: -m64 --k-induction --max-k-step 16
// EXPECT: Loop invariant candidate %\S+ \+ -1\*%\S+ in \[-5,-4\)$
// EXPECT: Loop invariant candidate %\S+ \+ -1\*%\S+ \+ %\S+ in \[0,1\)$
// EXPECT-NOT: Loop invariant candidate .* -1\*0 \+
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The recurrences tie these counters with constant starts folded into the
// range; no producer adds the same equality with the start as a term.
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
