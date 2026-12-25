// RUN: -m32 --property unreach-call --incremental-bmc --k-induction --max-k-step 2050
// RUN: -m64 --property unreach-call --incremental-bmc --k-induction --max-k-step 2050
// EXPECT: Deferring inductive step while finite base unwinding remains
// EXPECT: Proved by base case
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The step learns nothing from a loop that counts down, so only the finite
// base proves this scan.
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);

int main(void) {
  int a[2048], b[2048];
  for (int i = 0; i < 2048; ++i) {
    a[i] = __VERIFIER_nondet_int();
    b[i] = __VERIFIER_nondet_int();
  }
  for (int i = 2047; i >= 0; --i)
    if (a[i] != b[i])
      return 0;
  for (int i = 0; i < 2048; ++i)
    if (a[i] != b[i])
      reach_error();
}
