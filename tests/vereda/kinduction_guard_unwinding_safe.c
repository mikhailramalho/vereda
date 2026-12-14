// RUN: -m32 --k-induction --max-k-step 3 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 3 --no-summarize-array-loops
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The twin of kinduction_guard_unwinding_false: inner never reaches 170, so
// no outer iteration reaches the error and the step proves it.
extern void __VERIFIER_error(void);
int main(void) {
  for (unsigned outer = 0; outer < 100; ++outer)
    for (unsigned inner = 0; inner < 100; ++inner)
      if (outer == 10 && inner == 170) __VERIFIER_error();
}
