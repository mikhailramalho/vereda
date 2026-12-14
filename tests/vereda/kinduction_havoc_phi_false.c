// RUN: -m32 --k-induction --max-k-step 12 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 12 --no-summarize-array-loops
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: Inductive step unavailable
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// A loop-carried pointer alternates between two objects.
extern void __VERIFIER_assert(int);
static unsigned x;
static unsigned y;
int main(void) {
  unsigned *p = &y;
  for (unsigned i = 0; i < 8; ++i) {
    if (*p < 5) ++*p;
    p = i < 2 ? &y : &x;
    __VERIFIER_assert(x <= 4);
  }
}
