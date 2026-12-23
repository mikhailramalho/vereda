// RUN: -m32 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 5
// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 5
// EXPECT: ^VERIFICATION FAILED$
// An interval is no evidence of an actual failure. Replay the real
// increments and keep the failing case.
extern unsigned __VERIFIER_nondet_uint(void);
void reach_error(void) { __builtin_trap(); }
int main(void) {
  unsigned n = __VERIFIER_nondet_uint() & 3;
  unsigned a[4], total[1];
  total[0] = 4;
  for (unsigned i = 0; i < n; ++i)
    a[i] = i % 3;
  for (unsigned i = 0; i < n; ++i)
    total[0] = i ? total[0] + a[i] : 0;
  if (total[0] == 3)
    reach_error();
}
