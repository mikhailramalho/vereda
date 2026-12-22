// RUN: -m32 --property-file %S/properties/unreach-call.prp --max-k-step 9 --k-step 2
// RUN: -m64 --property-file %S/properties/unreach-call.prp --max-k-step 9 --k-step 2
// RUN: -m64 --property-file %S/properties/unreach-call.prp --max-k-step 9 --incremental-solver
// RUN: -m64 --property-file %S/properties/unreach-call.prp --max-k-step 9 --fresh-solver
// EXPECT: ^FALSE_REACH$
// EXPECT: reach_error
// The same site is impossible in the prefix, then reachable under a new guard.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
int main(void) {
  for (unsigned i = 0; ; ++i) {
    unsigned x = __VERIFIER_nondet_uint();
    if (x * x == 2 || (i == 5 && x == 41))
      reach_error();
  }
}
