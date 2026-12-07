// RUN: --incremental-bmc --max-k-step 16 --no-summarize-array-loops -m32
// RUN: --incremental-bmc --max-k-step 16 --no-summarize-array-loops --incremental-solver -m32
// RUN: --incremental-bmc --max-k-step 16 --no-summarize-array-loops -m64
// RUN: --incremental-bmc --max-k-step 16 --no-summarize-array-loops --incremental-solver -m64
// EXPECT: Resuming main
// EXPECT: Retiring completed loop checkpoint
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
volatile unsigned stamp;
__attribute__((noinline)) int first_test(volatile unsigned *p) {
  stamp = __VERIFIER_nondet_uint();
  return (*p)++ < 7;
}
__attribute__((noinline)) unsigned sum(unsigned n) {
  volatile unsigned first = 0, second = 0;
  unsigned caller = n + 11;
  unsigned sub = n ? sum(n - 1) : 0;
  while (first_test(&first)) {}
  while (second++ < 12) {}
  unsigned here = first + second;
  if (n == 0)
    return here;
  return caller + sub + here;
}
int main(void) {
  __VERIFIER_assert(sum(6) == 234);
}
