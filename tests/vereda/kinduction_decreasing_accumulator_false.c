// RUN: -m32 --k-induction --max-k-step 4
// RUN: -m64 --k-induction --max-k-step 4
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The counter has the same overshoot, but the accumulator decreases twice.
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assert(int);
int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n < 0 || n > 1000000)
    return 0;
  int k = n, i = 0;
  while (i < n) {
    k -= 2;
    i += 2;
  }
  int j = 0;
  while (j < n / 2) {
    __VERIFIER_assert(k > 0);
    --k;
    ++j;
  }
}
