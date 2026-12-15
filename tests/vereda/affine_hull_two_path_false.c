// Issue #1812: affine equalities over header phis and fixed cells.
// RUN: -m32 --incremental-bmc --k-induction --max-k-step 9 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 9 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$

extern int __VERIFIER_nondet_int(void);
void reach_error(void) { __builtin_trap(); }

int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n < 0 || n > 16) return 0;
  int a[16];
  for (int i = 0; i < n; ++i) a[i] = 4;
  long long sum[1] = {7};
  for (int i = 0; i < n;) {
    if (i + 1 < n) {
      sum[0] += a[i] + a[i + 1];
      i += 2;
    } else {
      sum[0] += a[i];
      ++i;
    }
  }
  if (n > 5 && sum[0] != (7 + 4 * n) + 1) reach_error();
  return 0;
}
