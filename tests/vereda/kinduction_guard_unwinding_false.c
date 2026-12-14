// RUN: -m32 --k-induction --max-k-step 3 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 3 --no-summarize-array-loops
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// A cut inner loop must remain an obligation in an assumed outer iteration.
extern void __VERIFIER_error(void);
int main(void) {
  for (unsigned outer = 0; outer < 100; ++outer)
    for (unsigned inner = 0; inner < 100; ++inner)
      if (outer == 10 && inner == 70) __VERIFIER_error();
}
