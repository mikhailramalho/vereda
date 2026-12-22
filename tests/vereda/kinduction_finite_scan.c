// RUN: -m32 --incremental-bmc --k-induction --max-k-step 2050 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 2050 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// EXPECT: Deferring inductive step while finite base unwinding remains
// EXPECT: Proved by base case
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);

int main(void) {
  int a[2048], b[2048];
  for (int i = 0; i < 2048; ++i) {
    a[i] = __VERIFIER_nondet_int();
    b[i] = __VERIFIER_nondet_int();
  }
  for (int i = 0; i < 2048; ++i)
    if (a[i] != b[i])
      return 0;
  for (int i = 0; i < 2048; ++i)
    if (a[i] != b[i])
      reach_error();
}
