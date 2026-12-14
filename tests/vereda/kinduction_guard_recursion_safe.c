// RUN: -m32 --k-induction --max-k-step 3 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 3 --no-summarize-array-loops
// EXPECT: ^VERIFICATION UNKNOWN: no verdict up to bound 3$
// EXPECT: Inductive step unavailable: unsupported: k-induction through recursion
// EXPECT-NOT: VERIFICATION FAILED
// The twin of kinduction_guard_recursion_false: depth never reaches 170.
// The step refuses recursion, so no bound covers the loop.
extern void __VERIFIER_error(void);
static unsigned last;
static void inner(unsigned outer, unsigned depth) {
  if (depth < 100) {
    if (outer == 10 && depth == 170) __VERIFIER_error();
    inner(outer, depth + 1);
    last = depth;
  }
}
int main(void) {
  for (unsigned outer = 0; outer < 100; ++outer)
    inner(outer, 0);
}
