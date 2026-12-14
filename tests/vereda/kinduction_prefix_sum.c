// From #1695
// RUN: -m32 --incremental-bmc --k-induction --max-k-step 8 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 8 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$

extern int __VERIFIER_nondet_int(void);
void reach_error(void) { __builtin_trap(); }

int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n < 1 || n > 1024)
    return 0;
  int a[1024], sum[1];
  a[0] = 1;
  for (int i = 1; i < n; ++i)
    a[i] = a[i - 1] + 3;
  for (int i = 0; i < n; ++i)
    a[i] -= 3 * i;
  sum[0] = 7;
  for (int i = 0; i < n; ++i)
    sum[0] += a[i];
  if (sum[0] != 7 + n)
    reach_error();
  return 0;
}

// Vereda: unmet EXPECT: ^VERIFICATION SUCCESSFUL$
// MODE: FUTURE
// Vereda: verdict UNKNOWN
