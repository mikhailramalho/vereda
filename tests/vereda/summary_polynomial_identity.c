// RUN: -m32 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 1
// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Compose two array writes before checking the modular polynomial.
extern unsigned __VERIFIER_nondet_uint(void);
void reach_error(void) { __builtin_trap(); }
int main(void) {
  unsigned n = __VERIFIER_nondet_uint() & 1023;
  unsigned long long a[1024];
  for (unsigned long long i = 0; i < n; ++i)
    a[i] = (i - 3) * (i + 3);
  for (unsigned long long i = 0; i < n; ++i)
    a[i] -= i * i;
  for (unsigned long long i = 0; i < n; ++i)
    if (a[i] != -9ULL)
      reach_error();
}
