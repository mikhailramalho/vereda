// RUN: -m32 --k-induction --max-k-step 301 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 301 --no-summarize-array-loops
// EXPECT: ^VERIFICATION FAILED
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// EXPECT: Inductive step
// EXPECT: Checking base bound k = 128 between inductive retries
// The inner loop is bounded. Its state is written across outer iterations.
extern void __VERIFIER_error(void);
extern unsigned __VERIFIER_nondet_uint(void);
static unsigned value;
int main(void) {
  unsigned outer = 0;
  while (outer < 300 && __VERIFIER_nondet_uint()) {
    for (unsigned j = 0; j < 100 && __VERIFIER_nondet_uint(); ++j) {
      ++value;
      if (outer == 0 && j == 99) __VERIFIER_error();
    }
    ++outer;
  }
}
