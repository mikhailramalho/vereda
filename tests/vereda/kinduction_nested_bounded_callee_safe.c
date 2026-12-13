// RUN: -m32 --k-induction --max-k-step 3 --no-summarize-array-loops --explicit-state-search=false
// RUN: -m64 --k-induction --max-k-step 3 --no-summarize-array-loops --explicit-state-search=false
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction at bound 3
// The inner loop is bounded. Its state is written across outer iterations.
extern void __VERIFIER_error(void);
static unsigned value;
static void inner(unsigned outer) {
  for (unsigned j = 0; j < 2; ++j) {
    ++value;
  }
}
static void run(void) {
  unsigned outer = 0;
  while (outer < 300) {
    inner(outer);
    if (value % 2 != 0) __VERIFIER_error();
    ++outer;
  }
  if (outer != 300) __VERIFIER_error();
}
int main(void) { run(); }
