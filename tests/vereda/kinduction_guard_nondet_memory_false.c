// RUN: --k-induction --max-k-step 3 --no-summarize-array-loops
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// Unlike scalar nondeterministic builtins, nondet_memory writes its destination.
extern void __VERIFIER_error(void);
extern void __VERIFIER_nondet_memory(void *, unsigned long);
static unsigned value;
int main(void) {
  for (unsigned i = 0; i < 100; ++i) {
    if (value != 0) __VERIFIER_error();
    __VERIFIER_nondet_memory(&value, sizeof value);
  }
}
