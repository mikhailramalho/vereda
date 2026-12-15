// RUN: -m32 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 2
// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 2
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// A store between scans must invalidate congruence of their folds.
extern unsigned __VERIFIER_nondet_uint(void);
void reach_error(void) { __builtin_trap(); }
int main(void) {
  unsigned a[1024], n = __VERIFIER_nondet_uint() & 1023u;
  unsigned sum = 0;
  for (unsigned i = 0; i < n; ++i)
    a[i] = __VERIFIER_nondet_uint();
  for (unsigned i = 0; i < n; ++i)
    sum += a[i];
  if (n) {
    unsigned *alias = a + n / 2;
    *alias ^= 1u;
  }
  for (unsigned i = 0; i < n; ++i)
    sum -= a[i];
  if (sum != 0)
    reach_error();
  return 0;
}
