// RUN: --k-induction --max-k-step 3 --no-summarize-array-loops
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The fixed-index write prevents using only the affine store as a havoc prefix.
extern void __VERIFIER_error(void);
static unsigned values[100];
int main(void) {
  for (unsigned i = 0; i < 100; ++i) {
    if (values[99] != 0) __VERIFIER_error();
    values[i] = 0;
    values[99] = 1;
  }
}
