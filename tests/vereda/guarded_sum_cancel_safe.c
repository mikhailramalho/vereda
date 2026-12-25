// RUN: -m32 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 8
// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 8
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: VERIFICATION FAILED
// Sums of the selected elements of an array cancel.
extern unsigned __VERIFIER_nondet_uint(void);
void reach_error(void) { __builtin_trap(); }
int main(void) {
  unsigned a[1024], n = __VERIFIER_nondet_uint() & 1023u;
  unsigned low = __VERIFIER_nondet_uint(), sum = 0;
  for (unsigned i = 0; i < n; ++i)
    a[i] = __VERIFIER_nondet_uint();
  for (unsigned i = 0; i < n; ++i)
    if (a[i] > low && a[i] != 77)
      sum += a[i];
  for (unsigned i = 0; i < n; ++i)
    if (a[i] != 77 && a[i] > low)
      sum -= a[i];
  if (sum != 0)
    reach_error();
  return 0;
}
