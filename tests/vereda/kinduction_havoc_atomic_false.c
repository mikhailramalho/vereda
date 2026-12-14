// RUN: -m32 --k-induction --max-k-step 12 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 12 --no-summarize-array-loops
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: Inductive step unavailable
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// A relaxed RMW updates the object selected by a loaded pointer.
extern void __VERIFIER_assert(int);
static unsigned x;
static unsigned *volatile slot = &x;
int main(void) {
  for (unsigned i = 0; i < 8; ++i) {
    if (*slot < 5) __atomic_fetch_add(slot, 1, __ATOMIC_RELAXED);
    __VERIFIER_assert(x <= 4);
  }
}
