// A loop whose constant count is past the bounded unroll, with an early exit
// per iteration: the guard of each iteration is a new term that grows, and a
// solver query on every one made the walk quadratic (7 s at 1,025 iterations,
// 26 s at 2,000; #1345).
// RUN: --no-incremental-bmc
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern int __VERIFIER_nondet_int(void);

int a[2], b[2];

int main(void) {
  int *p = __VERIFIER_nondet_int() ? a : b;
  for (int i = 0; i < 1500; i++) {
    if (__VERIFIER_nondet_int() == i)
      return 1;
    p[i & 1] = i;
  }
  return 0;
}
