// RUN: -m32 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 8
// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 8
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: VERIFICATION FAILED
extern unsigned __VERIFIER_nondet_uint(void);
void reach_error(void) { __builtin_trap(); }
void __VERIFIER_assert(int condition) { if (!condition) reach_error(); }
int main(void) {
  unsigned a[100000], n = __VERIFIER_nondet_uint() % 100001;
  unsigned divisor = __VERIFIER_nondet_uint();
  if (!divisor) return 0;
  int count = 0;
  for (unsigned i = 0; i < n; ++i) {
    a[i] = i + 1;
    if (i > n / 2 && count < 1) a[i] = i % divisor;
    if (a[i] == 0) ++count;
  }
  int seen = 0;
  for (unsigned i = 0; i < n; ++i) {
    if (a[i] == 0) ++seen;
    __VERIFIER_assert(seen < 2);
  }
  return 0;
}
