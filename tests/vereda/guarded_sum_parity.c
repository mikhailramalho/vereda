// RUN: -m32 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 1
// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 1
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The writer supplies no total. Ordinary induction preserves parity.
extern unsigned __VERIFIER_nondet_uint(void);
void reach_error(void) { __builtin_trap(); }
int main(void) {
  unsigned a[100000], n = __VERIFIER_nondet_uint() % 100001, s = 0;
  for (unsigned i = 0; i < n; ++i)
    a[i] = __VERIFIER_nondet_uint();
  for (unsigned i = 0; i < n; ++i)
    if (a[i] > 7)
      s += 2;
  if (s % 2)
    reach_error();
  return 0;
}
