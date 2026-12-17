// RUN: --property-file %S/properties/unreach-call.prp --k-induction
// RUN: --property-file %S/properties/unreach-call.prp --k-induction-parallel
// EXPECT: Checking base with a floating-point input candidate
// EXPECT: Checking bound k =
// EXPECT: ^FALSE_REACH$
// The trial completes with equal inputs. The unrestricted base must still
// check paths requiring distinct values.
extern double __VERIFIER_nondet_double(void);
extern void reach_error(void);

int main(void) {
  double a = __VERIFIER_nondet_double();
  double b = __VERIFIER_nondet_double();
  if (a >= 4.0 && b < 4.0)
    reach_error();
}
