// RUN: -m32 --k-induction --max-k-step 6 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 6 --no-summarize-array-loops
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The store's address recurs in the inner loop, not in the outer one: one
// outer iteration writes three elements, more than a prefix of one per
// outer iteration.
extern void __VERIFIER_error(void);
static unsigned values[100];
int main(void) {
  for (unsigned i = 0; i < 100; ++i) {
    if (i == 5 && values[2] != 0) __VERIFIER_error();
    if (i == 0)
      for (unsigned j = 0; j < 3; ++j)
        values[j] = 1;
  }
}
