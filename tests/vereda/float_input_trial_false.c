// RUN: --property-file %S/properties/unreach-call.prp --k-induction --witness -
// RUN: --property-file %S/properties/unreach-call.prp --k-induction-parallel --witness -
// EXPECT: Checking base with a floating-point input candidate
// EXPECT: result == 0x1.4p1
// EXPECT: ^FALSE_REACH$
// EXPECT-NOT: Checking bound k =
// The endpoint must come from the program and survive in the witness.
extern float __VERIFIER_nondet_float(void);
extern void reach_error(void);

int main(void) {
  float a = __VERIFIER_nondet_float();
  float b = __VERIFIER_nondet_float();
  if (a >= 2.5f && b >= 2.5f && a + b == 5.0f)
    reach_error();
}
