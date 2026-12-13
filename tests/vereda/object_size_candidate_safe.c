// RUN: --k-induction --max-k-step 5 --no-summarize-array-loops
// EXPECT: Loop invariant candidate %i[.0-9]* in \[0,64\)
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Disable summaries to exercise the inductive step even with a known sentinel.
// A search for the zero that ends A (loop-acceleration/array_4): its exit
// test says nothing about i, but A's size bounds it, and the bound is
// inductive because the loop keeps A[63] == 0.
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assert(int);
int main(void) {
  int A[64];
  int i;
  for (i = 0; i < 63; i++)
    A[i] = __VERIFIER_nondet_int();
  A[63] = 0;
  for (i = 0; A[i] != 0; i++) {
  }
  __VERIFIER_assert(i <= 63);
  return 0;
}
