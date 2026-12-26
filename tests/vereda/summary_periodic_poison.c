// RUN: -m32 --incremental-bmc --max-k-step 1
// RUN: -m64 --incremental-bmc --max-k-step 1
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT-NOT: Summarised
// EXPECT-NOT: VERIFICATION FAILED
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int main(void) {
  unsigned seed = __VERIFIER_nondet_uint();
  for (unsigned i = 0;; ++i) {
    unsigned x = seed << i;
    __VERIFIER_assert(i < 64 || x == 0);
  }
}
