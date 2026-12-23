// RUN: -m32 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 5
// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 5
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The relaxed bound admits 2. No real prefix takes that value.
extern unsigned __VERIFIER_nondet_uint(void);
void reach_error(void) { __builtin_trap(); }
int main(void) {
  unsigned n = __VERIFIER_nondet_uint() & 3;
  unsigned a[4], total[1];
  total[0] = 0;
  for (unsigned i = 0; i < n; ++i)
    a[i] = i % 3;
  for (unsigned i = 0; i < n; ++i)
    total[0] += a[i];
  if (total[0] == 2)
    reach_error();
}
