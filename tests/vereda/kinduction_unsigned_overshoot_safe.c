// RUN: -m32 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 1
// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction at bound 1
extern unsigned long __VERIFIER_nondet_ulong(void);
void reach_error(void) { __builtin_trap(); }

int main(void) {
  unsigned long n = __VERIFIER_nondet_ulong();
  if (n > 31) return 0;
  unsigned long k = n;
  for (unsigned long i = 0; i < n; i += 3)
    --k;
  for (unsigned long j = 0; j < n / 3; ++j) {
    if (k == 0) reach_error();
    --k;
  }
  return 0;
}
