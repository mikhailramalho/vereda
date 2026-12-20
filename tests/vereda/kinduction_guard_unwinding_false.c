// EXPECT: ^VERIFICATION FAILED$
// RUN: -m32 --k-induction --max-k-step 3 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 3 --no-summarize-array-loops
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// Concrete inner iterations run to the violation in the outer prefix.
extern void __VERIFIER_error(void);
int main(void) {
  for (unsigned outer = 0; outer < 100; ++outer)
    for (unsigned inner = 0; inner < 100; ++inner)
      if (outer == 10 && inner == 70) __VERIFIER_error();
}
