// RUN: -m32 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 8
// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 8
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: VERIFICATION FAILED
// Counts elements that match a predicate other than a test for zero.
extern unsigned __VERIFIER_nondet_uint(void);
void reach_error(void) { __builtin_trap(); }
void __VERIFIER_assert(int condition) { if (!condition) reach_error(); }
int main(void) {
  unsigned a[100000], n = __VERIFIER_nondet_uint() % 100001;
  int count = 0;
  for (unsigned i = 0; i < n; ++i) {
    a[i] = i;
    if (i > n / 2 && count < 1) a[i] = __VERIFIER_nondet_uint();
    if (a[i] > 200000) ++count;
  }
  int seen = 0;
  for (unsigned i = 0; i < n; ++i) {
    if (!(a[i] <= 200000)) seen = 1 + seen;
    __VERIFIER_assert(seen < 2);
  }
  return 0;
}
