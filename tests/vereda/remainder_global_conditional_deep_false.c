// RUN: -m32 --incremental-bmc --k-induction --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --property-file %S/properties/unreach-call.prp
// EXPECT: Retiring inconclusive loop invariant candidate @g urem 3 in
// EXPECT: ^VERIFICATION FAILED$
// The residue is inductive but cannot exclude 297. The first possible
// violation needs 49 increments of six and one of three.
extern unsigned __VERIFIER_nondet_uint(void);
void reach_error(void) { __builtin_trap(); }

static unsigned g;
static void advance(void) { g += __VERIFIER_nondet_uint() ? 3 : 6; }

int main(void) {
  for (unsigned i = 0; i < 600; i += 6) {
    if (__VERIFIER_nondet_uint())
      advance();
    if (g == 297)
      reach_error();
  }
  return 0;
}
