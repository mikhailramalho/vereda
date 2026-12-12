// RUN: -m32 --k-induction --max-k-step 6 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 6 --no-summarize-array-loops
// Keep the bound at the first error. A larger folding budget lets the
// base walk find it before the inductive step exercises this guard.
// EXPECT: Inductive step
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// A destination must survive lifting through more than one callee formal.
extern void __VERIFIER_error(void);
static volatile unsigned value;
static void advance(volatile unsigned *p) { ++*p; }
static void relay(volatile unsigned *p) { advance(p); }
int main(void) {
  for (unsigned i = 0; i < 100; ++i) {
    relay(&value);
    if (value == 6) __VERIFIER_error();
  }
}
