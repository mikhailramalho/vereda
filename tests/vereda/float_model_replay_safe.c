// RUN: -m32 --k-induction --property-file %S/properties/unreach-call.prp
// RUN: -m64 --k-induction --property-file %S/properties/unreach-call.prp
// EXPECT-NOT: Checking concrete failure from floating-point model replay
// EXPECT: Retrying exact base FP checks
// EXPECT: ^VERIFICATION SUCCESSFUL$
// An abstract product can reach four even though the exact
// product of these two floats rounds below four.
extern float __VERIFIER_nondet_float(void);
extern void reach_error(void);

int main(void) {
  float x = __VERIFIER_nondet_float(), y = __VERIFIER_nondet_float();
  if (x > 1 && x < 2 && y > 1 && y < 2 && x != y && x * y >= 4)
    reach_error();
}
