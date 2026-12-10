// RUN: -m32 --k-induction --max-k-step 5 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 5 --no-summarize-array-loops
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
// The first iteration preserves divisibility; the next can break it.
int main(void) {
  unsigned i = 0;
  while (i < 4) {
    unsigned stride = (i == 0 || __VERIFIER_nondet_uint()) ? 3 : 1;
    i += stride;
  }
  __VERIFIER_assert(i % 3 == 0);
}
