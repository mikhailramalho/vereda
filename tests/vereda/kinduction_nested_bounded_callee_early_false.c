// RUN: -m32 --k-induction --max-k-step 3 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 3 --no-summarize-array-loops
// EXPECT: ^VERIFICATION (FAILED|UNKNOWN)
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// EXPECT: Inductive step k = 3 inconclusive
// The inner loop is bounded. Its state is written across outer iterations.
extern void __VERIFIER_error(void);
extern unsigned __VERIFIER_nondet_uint(void);
static unsigned value;
static void inner(unsigned outer) {
  for (unsigned j = 0; j < 100 && __VERIFIER_nondet_uint(); ++j) {
    ++value;
    if (outer == 0 && j == 99) __VERIFIER_error();
  }
}
static void run(void) {
  unsigned outer = 0;
  while (outer < 300) {
    inner(outer);
    ++outer;
  }
}
int main(void) { run(); }
