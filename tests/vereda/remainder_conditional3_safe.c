// RUN: -m32 --k-induction --max-k-step 5 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 5 --no-summarize-array-loops
// EXPECT: Loop invariant candidate .* urem 3 in
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: VERIFICATION FAILED
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int main(void) {
  unsigned i = 0;
  while (i < 3000000) {
    unsigned stride = __VERIFIER_nondet_uint() ? 3 : 6;
    i += stride;
  }
  __VERIFIER_assert(i % 3 == 0);
}
