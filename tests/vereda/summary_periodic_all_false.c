// RUN: -m32 --multi-property --incremental-bmc --max-k-step 1
// RUN: -m64 --multi-property --incremental-bmc --max-k-step 1
// EXPECT: Summarised
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED +\[main.assertion.1\]
// EXPECT: FAILED +\[main.assertion.2\]
extern void __VERIFIER_assert(int);
extern unsigned __VERIFIER_nondet_uint(void);
int main(void) {
  unsigned seed = __VERIFIER_nondet_uint();
  for (unsigned i = 0;; ++i) {
    __VERIFIER_assert(i + seed != 30000);
    __VERIFIER_assert(i + seed != 60000);
  }
}
