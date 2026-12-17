// RUN: -m32 --property-file %S/properties/no-overflow.prp --incremental-bmc --k-induction --max-k-step 1
// RUN: -m64 --property-file %S/properties/no-overflow.prp --incremental-bmc --k-induction --max-k-step 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: VERIFICATION FAILED
// Each checked partial total stays within n shorts of its start, so
// neither the sum nor the cancelling difference can overflow.
extern short __VERIFIER_nondet_short(void);
int main(void) {
  int n = __VERIFIER_nondet_short();
  if (n < 1)
    return 0;
  short a[n];
  for (int i = 0; i < n; i++)
    a[i] = __VERIFIER_nondet_short();
  long long sum = 0;
  for (int i = 0; i < n; i++)
    sum = sum + a[i];
  for (int i = 0; i < n; i++)
    sum = sum - a[i];
  return sum != 0;
}
