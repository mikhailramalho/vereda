// RUN: --k-induction --max-k-step 3 --max-inductive-step 1
// EXPECT: Inductive step product abstraction SAT; solving exact step
// EXPECT: Proved by k-induction at bound 3
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);

int main(void) {
  for (unsigned i = 0; i < 100; ++i) {
    unsigned x = __VERIFIER_nondet_uint();
    unsigned y = __VERIFIER_nondet_uint();
    if (x >= 2 && x < 16 && y >= 2 && y < 16)
      __VERIFIER_assert(x * y != 7);
  }
}
