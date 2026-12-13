// RUN: -m32 --k-induction --max-k-step 12 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 12 --no-summarize-array-loops
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: Inductive step unavailable
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The new destination was not in the slot at loop entry.
extern void __VERIFIER_assert(int);
static unsigned x;
static unsigned other, *slot = &other;
int main(void) {
  for (unsigned i = 0; i < 8; ++i) {
    if (i == 1) slot = &x;
    if (*slot < 5) ++*slot;
    __VERIFIER_assert(x <= 4);
  }
}
