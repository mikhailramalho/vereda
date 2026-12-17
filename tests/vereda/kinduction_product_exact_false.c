// RUN: --k-induction-parallel --max-k-step 5
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);

int main(void) {
  for (unsigned i = 0; i < 100; ++i) {
    unsigned x = __VERIFIER_nondet_uint();
    unsigned y = __VERIFIER_nondet_uint();
    if (i >= 3 && x >= 2 && x < 16 && y >= 2 && y < 16)
      __VERIFIER_assert(x * y != 6);
  }
}
