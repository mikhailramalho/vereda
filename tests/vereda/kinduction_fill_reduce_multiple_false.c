// Check two independent forms, with both insertions and replacements.
// RUN: -m32 --incremental-bmc --k-induction --max-k-step 7 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 7 --property-file %S/properties/unreach-call.prp
// EXPECT: Loop invariant candidate affine reduction
// EXPECT: ^VERIFICATION FAILED$

extern int __VERIFIER_nondet_int(void);
void reach_error(void) { __builtin_trap(); }

int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n < 5 || n > 1023)
    return 0;
  int a[1024];
  for (int i = 0; i < n; ++i)
    a[i] = 3;
  a[1] = 2;
  a[4] = 8;
  a[1] = 5;
  long long x[1] = {10}, y[1] = {1};
  for (int i = 0; i < n; ++i) {
    x[0] += a[i];
    y[0] -= a[i];
  }
  if (x[0] != 17 + 3*n || y[0] != -6 - 3*n + (n > 5))
    reach_error();
  return 0;
}
