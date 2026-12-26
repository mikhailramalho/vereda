// RUN: -m32 --incremental-bmc --max-k-step 1
// RUN: -m64 --incremental-bmc --max-k-step 1
// EXPECT: Summarised
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED +\[main.assertion.2\]
extern void __VERIFIER_assert(int);
extern unsigned __VERIFIER_nondet_uint(void);
unsigned seed;
static unsigned value(unsigned i) { return seed + i; }
int main(void) {
  seed = __VERIFIER_nondet_uint();
  for (unsigned i = 0;; ++i) {
    __VERIFIER_assert(value(i) - i == seed);
    __VERIFIER_assert(value(i) != 123);
  }
}
