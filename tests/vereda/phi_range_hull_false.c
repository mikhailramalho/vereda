// RUN: --unwind 12
// RUN: -m32 --unwind 12
// RUN: --incremental-bmc --max-k-step 12
// RUN: -m32 --incremental-bmc --max-k-step 12
// EXPECT: ^VERIFICATION FAILED$
// One return admits a small size: taking the other return's stronger bound
// at the join would incorrectly remove the error.
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
extern void reach_error(void);

static int size(void) {
  if (__VERIFIER_nondet_int()) {
    int a = __VERIFIER_nondet_int();
    __VERIFIER_assume(a >= 128 && a <= 256);
    return a;
  }
  int b = __VERIFIER_nondet_int();
  __VERIFIER_assume(b >= 1 && b <= 256);
  return b;
}

int main(void) {
  int n = size();
  for (int i = 0; i < n; ++i)
    if (i == 11)
      return 0;
  reach_error();
}
