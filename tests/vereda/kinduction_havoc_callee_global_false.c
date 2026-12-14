// RUN: -m32 --k-induction --max-k-step 12 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 12 --no-summarize-array-loops
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: Inductive step unavailable
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// A transitive call updates a pointer-bearing object.
extern void __VERIFIER_assert(int);
static struct box { unsigned v; unsigned *p; } x;
static void inc(void) { if (*x.p < 5) ++*x.p; }
static void outer(void) { inc(); }
int main(void) {
  x.p = &x.v;
  for (unsigned i = 0; i < 8; ++i) {
    outer();
    __VERIFIER_assert(x.v <= 4);
  }
}
