// RUN: -m32 --k-induction --max-k-step 12 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 12 --no-summarize-array-loops
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: Inductive step unavailable
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// A callee loads a pointer stored by the caller.
extern void __VERIFIER_assert(int);
static unsigned x;
static void inc(unsigned **pp) { if (**pp < 5) ++**pp; }
int main(void) {
  unsigned *p = &x;
  for (unsigned i = 0; i < 8; ++i) {
    inc(&p);
    __VERIFIER_assert(x <= 4);
  }
}
