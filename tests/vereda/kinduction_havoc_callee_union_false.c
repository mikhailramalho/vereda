// RUN: -m32 --k-induction --max-k-step 12 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 12 --no-summarize-array-loops
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: Inductive step unavailable
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The second call must contribute a distinct actual.
extern void __VERIFIER_assert(int);
static unsigned x;
static void inc(unsigned *p) { if (*p < 5) ++*p; }
int main(void) {
  unsigned y = 0;
  for (unsigned i = 0; i < 8; ++i) {
    inc(&y);
    inc(&x);
    __VERIFIER_assert(x <= 4);
  }
}
