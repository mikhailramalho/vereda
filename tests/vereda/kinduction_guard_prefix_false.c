// RUN: -m32 --k-induction --max-k-step 6 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 6 --no-summarize-array-loops
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern void __VERIFIER_error(void);
static unsigned values[100];
int main(void) {
  for (unsigned i = 0; i < 100; ++i) {
    values[i] = 0;
    // The affine prefix never covers this store before the check.
    if (i == 0) values[99] = 1;
    if (i == 5 && values[99] != 0) __VERIFIER_error();
  }
}
