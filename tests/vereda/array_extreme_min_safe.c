// RUN: -m32 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 1
// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 1
// EXPECT: Proved by bounded reduction at bound 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
extern void reach_error(void);

int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n < 1 || n > 4096)
    return 0;
  int a[n], b[n];
  int m = 0;
  for (int i = 0; i < n; ++i) {
    __VERIFIER_assume(a[i] >= -5 && a[i] <= 5);
    if (m > a[i])
      m = a[i];
  }
  for (int i = 0; i < n; ++i)
    b[i] = a[i] - m;
  int k = 0;
  for (int i = 0; i < n; ++i)
    k = k + b[i] + i;
  if (k < 0)
    reach_error();
}
