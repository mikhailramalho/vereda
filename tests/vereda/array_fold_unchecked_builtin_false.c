// RUN: -m32 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 2
// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 2
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The overflow flag of the builtin is ignored, so the sum wraps without a
// trap: an even number of 2^31 addends totals zero. The fold must not
// treat the update as checked.
extern unsigned __VERIFIER_nondet_uint(void);
void reach_error(void) { __builtin_trap(); }
int main(void) {
  unsigned a[1024], n = __VERIFIER_nondet_uint() & 1023u;
  for (unsigned i = 0; i < n; ++i)
    a[i] = __VERIFIER_nondet_uint() | 0x80000000u;
  unsigned sum = 0;
  for (unsigned i = 0; i < n; ++i)
    (void)__builtin_add_overflow(sum, a[i] & 0x80000000u, &sum);
  if (n > 500 && sum == 0)
    reach_error();
  return 0;
}
