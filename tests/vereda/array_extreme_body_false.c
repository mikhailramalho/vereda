// RUN: -m32 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 7
// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 7
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: Proved by bounded reduction
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
extern void reach_error(void);

int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n < 1 || n > 3)
    return 0;
  int a[n];
  int m = 0;
  for (int i = 0; i < n; ++i) {
    if (a[i] == 6)
      reach_error();
    __VERIFIER_assume(a[i] >= -5 && a[i] <= 5);
    if (m > a[i])
      m = a[i];
  }
  if (m > 0)
    reach_error();
}
