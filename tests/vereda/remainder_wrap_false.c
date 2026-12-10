// RUN: -m32 --k-induction --max-k-step 5 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 5 --no-summarize-array-loops
// EXPECT: Dropped loop invariant candidate .* urem 3 in
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
// Four additions reach 2 after unsigned wrapping and lose divisibility.
int main(void) {
  unsigned i = 4294967286u;
  while (__VERIFIER_nondet_uint())
    i += 3;
  __VERIFIER_assert(i % 3 == 0);
}
