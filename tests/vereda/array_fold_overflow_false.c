// RUN: -m32 --property-file %S/properties/no-overflow.prp --incremental-bmc --k-induction --max-k-step 4
// RUN: -m64 --property-file %S/properties/no-overflow.prp --incremental-bmc --k-induction --max-k-step 4
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The first subtraction from a total that starts near INT_MIN overflows.
extern short __VERIFIER_nondet_short(void);
int main(void) {
  int n = __VERIFIER_nondet_short();
  if (n < 1)
    return 0;
  short a[n];
  for (int i = 0; i < n; i++)
    a[i] = __VERIFIER_nondet_short();
  int sum = -2147483647 - 1 + 1000;
  for (int i = 0; i < n; i++)
    sum = sum - a[i];
  return sum == 0;
}
