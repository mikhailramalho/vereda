// Issue #1812: affine equalities over header phis and fixed cells.
// MODE: FUTURE
// RUN: -m32 --incremental-bmc --k-induction --max-k-step 9 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 9 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$

extern int __VERIFIER_nondet_int(void);
void reach_error(void) { __builtin_trap(); }

int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n < 0 || n > 16) return 0;
  int a[16];
  for (int i = 0; i < n; ++i) a[i] = 4;
  long long sum[1] = {7};
  for (int round = 0; round < 3; ++round)
    for (int i = 0; i < n; ++i) sum[0] += a[i];
  if (sum[0] != 7 + 12 * n) reach_error();
  return 0;
}

// Vereda: verdict UNKNOWN
