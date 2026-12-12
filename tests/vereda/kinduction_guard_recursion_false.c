// RUN: -m32 --k-induction --max-k-step 3 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 3 --no-summarize-array-loops
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT: k-induction through recursion
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// A cut recursion must remain an obligation in an assumed outer iteration.
// The step refuses recursion today; with that refusal and the obligation
// both gone, this program is reported SUCCESSFUL. The store after the call
// keeps it from becoming a loop.
extern void __VERIFIER_error(void);
static unsigned last;
static void inner(unsigned outer, unsigned depth) {
  if (depth < 100) {
    if (outer == 10 && depth == 70) __VERIFIER_error();
    inner(outer, depth + 1);
    last = depth;
  }
}
int main(void) {
  for (unsigned outer = 0; outer < 100; ++outer)
    inner(outer, 0);
}
