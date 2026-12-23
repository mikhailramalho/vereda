// RUN: -m32 --k-induction --property-file %S/properties/unreach-call.prp
// RUN: -m64 --k-induction --property-file %S/properties/unreach-call.prp
// EXPECT: Checking concrete failure from floating-point model replay
// EXPECT: ^VERIFICATION FAILED$
// Equal input values cannot expose this error. Every pair of distinct
// values in the interval has a positive product.
extern float __VERIFIER_nondet_float(void);
extern void reach_error(void);

int main(void) {
  float x = __VERIFIER_nondet_float(), y = __VERIFIER_nondet_float();
  if (x > 1 && x < 2 && y > 1 && y < 2 && x != y && x * y > 0)
    reach_error();
}
