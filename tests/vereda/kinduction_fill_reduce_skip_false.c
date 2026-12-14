// RUN: -m32 --incremental-bmc --k-induction --max-k-step 9 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 9 --property-file %S/properties/unreach-call.prp
// EXPECT: Loop invariant candidate affine reduction
// EXPECT: Dropped loop invariant candidate written prefix
// EXPECT: ^VERIFICATION FAILED$

extern int __VERIFIER_nondet_int(void);
void reach_error(void) { __builtin_trap(); }

int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n < 0 || n > 63)
    return 0;
  int a[64];
  a[4] = 0;
  for (int i = 0; i < n; ++i)
    if (i != 4)
      a[i] = 4;
  long long sum[1] = {0};
  for (int i = 0; i < n; ++i)
    if (a[i] == 4)
      sum[0] += a[i];
    else
      sum[0] *= a[i];
  if (sum[0] != 4 * n)
    reach_error();
  return 0;
}
