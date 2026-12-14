// RUN: -m32 --k-induction --max-k-step 12 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 12 --no-summarize-array-loops
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: Inductive step unavailable
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// A variable slot can choose either target.
extern void __VERIFIER_assert(int);
static unsigned x;
static unsigned y, *slots[2] = { &y, &x };
int main(void) {
  for (unsigned i = 0; i < 8; ++i) {
    unsigned *p = slots[i >= 2];
    if (*p < 5) ++*p;
    __VERIFIER_assert(x <= 4);
  }
}
