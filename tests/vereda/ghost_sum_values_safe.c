// RUN: -m32 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 8
// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 8
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: VERIFICATION FAILED
// A later loop sums the values an earlier one wrote and added.
extern unsigned __VERIFIER_nondet_uint(void);
void reach_error(void) { __builtin_trap(); }
int main(void) {
  unsigned a[100000], n = __VERIFIER_nondet_uint() % 100001;
  unsigned written = 0, read = 0;
  for (unsigned i = 0; i < n; ++i) {
    unsigned x = __VERIFIER_nondet_uint();
    a[i] = x;
    written += x;
  }
  for (unsigned i = 0; i < n; ++i)
    read += a[i];
  if (written != read)
    reach_error();
  return 0;
}
