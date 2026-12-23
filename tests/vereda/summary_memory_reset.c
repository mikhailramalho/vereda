// RUN: -m32 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 5
// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 5
// EXPECT: Proved by bounded reduction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Loop entry resets the accumulator. Later increments are nonuniform.
extern unsigned __VERIFIER_nondet_uint(void);
void reach_error(void) { __builtin_trap(); }
int main(void) {
  unsigned n = __VERIFIER_nondet_uint() & 1023;
  unsigned a[1024], total[1];
  total[0] = 13;
  for (unsigned i = 0; i < n; ++i)
    a[i] = i % 3;
  for (unsigned i = 0; i < n; ++i)
    total[0] = i ? total[0] + a[i] : 5;
  if (n ? total[0] > 5 + 2 * (n - 1) : total[0] != 13)
    reach_error();
}
