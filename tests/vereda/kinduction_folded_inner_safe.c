// RUN: -m32 --k-induction --max-k-step 9 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --k-induction --max-k-step 9 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction at bound 1
// EXPECT-NOT: Reachable inner cut
// The fourth update is needed before checking the value on exit.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_error(void);
void reach_error(void) { __VERIFIER_error(); }
int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  for (unsigned i = 0; i < n && __VERIFIER_nondet_uint(); ++i) {
    unsigned x = 0;
    for (unsigned j = 0; j < 4; ++j)
      x = 3 * x + 1;
    if (x != 40)
      reach_error();
  }
  return 0;
}
