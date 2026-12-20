// EXPECT: Proved by base case \(complete unwinding\)
// RUN: -m32 --k-induction --max-k-step 3 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 3 --no-summarize-array-loops
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The inner loop is bounded. Its state is written across outer iterations.
extern void __VERIFIER_error(void);
static unsigned value;
int main(void) {
  unsigned outer = 0;
  while (outer < 300) {
  for (unsigned j = 0; j < 2; ++j) {
    ++value;
  }
    if (value % 2 != 0) __VERIFIER_error();
    ++outer;
  }
  if (outer != 300) __VERIFIER_error();
}
