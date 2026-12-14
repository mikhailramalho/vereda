// RUN: -m32 --k-induction --max-k-step 12 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 12 --no-summarize-array-loops
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: Inductive step unavailable
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// A successful CAS writes through an indirect destination.
extern void __VERIFIER_assert(int);
static unsigned x;
static unsigned *volatile slot = &x;
int main(void) {
  for (unsigned i = 0; i < 8; ++i) {
    unsigned n = *slot;
    if (n < 5) __atomic_compare_exchange_n(slot, &n, n + 1, 0, 0, 0);
    __VERIFIER_assert(x <= 4);
  }
}
