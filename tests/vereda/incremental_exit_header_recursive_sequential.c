// RUN: --incremental-bmc --max-k-step 8 --no-summarize-array-loops
// RUN: --incremental-bmc --max-k-step 8 --no-summarize-array-loops --incremental-solver
// EXPECT: Resuming main
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void __VERIFIER_assert(int);
__attribute__((noinline)) unsigned sum(unsigned n) {
  volatile unsigned first = 0, second = 0;
  while (first++ < 1) {}
  while (second++ < 3) {}
  unsigned here = first + second;
  if (n == 0)
    return here;
  return n + sum(n - 1) + here;
}
int main(void) {
  __VERIFIER_assert(sum(6) == 63);
}
