// RUN: -m32 --k-induction --max-k-step 12 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 12 --no-summarize-array-loops
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: Inductive step unavailable
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// A pointer escaped into a callee slot still names private stack storage.
extern void __VERIFIER_assert(int);
static unsigned *slot;
static void bump(void) { if (*slot < 5) ++*slot; }
int main(void) {
  unsigned x = 0;
  slot = &x;
  for (unsigned i = 0; i < 8; ++i) {
    bump();
    __VERIFIER_assert(x <= 4);
  }
}
