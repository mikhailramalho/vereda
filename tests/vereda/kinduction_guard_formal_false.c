// RUN: -m32 --k-induction --max-k-step 6 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 6 --no-summarize-array-loops
// Keep the bound at the first error. A larger folding budget lets the
// base walk find it before the inductive step exercises this guard.
// EXPECT: Inductive step
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The destination written through this effect must belong to the havoc plan.
extern void __VERIFIER_error(void);
static volatile unsigned value;
static void advance(volatile unsigned *p) { ++*p; }
int main(void) {
  for (unsigned i = 0; i < 100; ++i) {
    advance(&value);
    if (value == 6) __VERIFIER_error();
  }
}
