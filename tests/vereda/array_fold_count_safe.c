// RUN: -m32 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 1
// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: VERIFICATION FAILED
// Arbitrary immutable elements, including zero trips and modular wrap.
extern unsigned __VERIFIER_nondet_uint(void);
void reach_error(void) { __builtin_trap(); }
int main(void) {
  unsigned a[1024], n = __VERIFIER_nondet_uint() & 1023u;
  unsigned sum = 0, seen = 0;
  for (unsigned i = 0; i < n; ++i)
    a[i] = __VERIFIER_nondet_uint();
  for (unsigned i = 0; i < n; ++i)
    sum += (a[i] == 0);
  for (unsigned i = 0; i < n; ++i)
    seen += (a[i] == 0);
  if (sum != seen)
    reach_error();
  return 0;
}
