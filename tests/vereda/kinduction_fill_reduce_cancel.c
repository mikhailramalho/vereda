// RUN: -m32 --incremental-bmc --k-induction --max-k-step 9 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 9 --property-file %S/properties/unreach-call.prp
// EXPECT: Loop invariant candidate affine reduction
// EXPECT: ^VERIFICATION SUCCESSFUL$

extern int __VERIFIER_nondet_int(void);
void reach_error(void) { __builtin_trap(); }

int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n < 0 || n > 63)
    return 0;
  int a[64];
  for (int i = 0; i < n; ++i)
    a[i] = 4;
  int sum = 7;
  for (int i = 0; i < n; ++i)
    sum += a[i];
  for (int i = 0; i < n; ++i)
    sum -= a[i];
  if (sum != 7)
    reach_error();
  return 0;
}
