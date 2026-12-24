// RUN: -m32 --k-induction --k-step 2 --property-file %S/properties/unreach-call.prp --no-scalar-reachability
// RUN: -m64 --k-induction --k-step 2 --property-file %S/properties/unreach-call.prp --no-scalar-reachability
// EXPECT: Checking base bound k = 3 during inductive walk
// EXPECT: ^TRUE$
// EXPECT: Proved by k-induction at bound 1
// The larger reachable prefix still has an open outer loop. Resume the
// same step and prove the assertion even on paths through the inner loop.
extern void reach_error(void);
extern unsigned __VERIFIER_nondet_uint(void);

int main(void) {
  unsigned x = __VERIFIER_nondet_uint() & 31u;
  for (unsigned t = 0; __VERIFIER_nondet_uint(); ++t) {
    if (t > 10)
      for (unsigned j = 0; j < 40; ++j)
        x = (x ^ (x >> 7)) * 31u & 31u;
    if (x > 31u)
      reach_error();
  }
}
