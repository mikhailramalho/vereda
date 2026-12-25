// RUN: -m32 --property unreach-call --incremental-bmc --k-induction --max-k-step 2050
// RUN: -m64 --property unreach-call --incremental-bmc --k-induction --max-k-step 2050
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The second loop shows that the arrays agree, so no unwinding is needed.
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
