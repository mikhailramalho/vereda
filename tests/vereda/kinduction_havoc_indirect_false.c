// RUN: -m32 --k-induction --max-k-step 12 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 12 --no-summarize-array-loops
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: Inductive step unavailable
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// Read the target through two mutable links.
extern void __VERIFIER_assert(int);
static unsigned x;
static unsigned *volatile slot = &x;
static unsigned *volatile *volatile ref = &slot;
int main(void) {
  for (unsigned i = 0; i < 8; ++i) {
    if (**ref < 5) ++**ref;
    __VERIFIER_assert(x <= 4);
  }
}
