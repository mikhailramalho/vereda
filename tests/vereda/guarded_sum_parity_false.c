// RUN: -m32 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 3
// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 3
// EXPECT: ^VERIFICATION FAILED$
// An odd step can break parity even when the first iteration skips it.
extern unsigned __VERIFIER_nondet_uint(void);
void reach_error(void) { __builtin_trap(); }
int main(void) {
  unsigned a[100000], n = __VERIFIER_nondet_uint() % 100001, s = 0;
  for (unsigned i = 0; i < n; ++i)
    a[i] = __VERIFIER_nondet_uint();
  for (unsigned i = 0; i < n; ++i)
    if (a[i] > 7)
      s += i ? 3 : 2;
  if (s % 2)
    reach_error();
  return 0;
}
