// RUN: --unwind 12
// RUN: -m32 --unwind 12
// RUN: --incremental-bmc --max-k-step 12
// RUN: -m32 --incremental-bmc --max-k-step 12
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Walk time:.*\(0 checks,
// Every return path bounds its own value. Their join must retain the bounds
// on the returned value, so the loop cannot exit before its early return.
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
  __VERIFIER_assume(b >= 128 && b <= 256);
  return b;
}

int main(void) {
  int n = size();
  for (int i = 0; i < n; ++i)
    if (i == 11)
      return 0;
  reach_error();
}
