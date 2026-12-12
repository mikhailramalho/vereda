// RUN: -m32 --k-induction --max-k-step 6 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 6 --no-summarize-array-loops
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: VERIFICATION FAILED
extern void __VERIFIER_error(void);
extern void __VERIFIER_nondet_memory(void *, unsigned long);
static unsigned value;
int main(void) {
  // The write and check cannot both occur in a two-iteration step.
  for (unsigned i = 0; i < 100; ++i) {
    if (i == 0) __VERIFIER_nondet_memory(&value, sizeof value);
    if (i == 4) value = 0;
    if (i == 5 && value != 0) __VERIFIER_error();
  }
}
