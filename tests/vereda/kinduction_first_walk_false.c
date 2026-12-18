// RUN: -m32 --k-induction --k-step 2 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --k-induction --k-step 2 --property-file %S/properties/unreach-call.prp
// EXPECT: Checking base bound k = 3 during inductive walk
// EXPECT: ^FALSE_REACH$
// The arbitrary outer header can enter the inner loop. The reachable
// prefix fails before entering it.
extern void reach_error(void);
extern unsigned __VERIFIER_nondet_uint(void);

int main(void) {
  unsigned x = __VERIFIER_nondet_uint();
  for (unsigned t = 0; __VERIFIER_nondet_uint(); ++t) {
    if (t > 10)
      for (unsigned j = 0; j < 40; ++j)
        x = (x ^ (x >> 7)) * 31u;
    if (t == 2 && x == 0)
      reach_error();
  }
}
