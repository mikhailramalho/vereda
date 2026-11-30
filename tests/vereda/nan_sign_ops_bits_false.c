// RUN: --property-file %S/properties/unreach-call.prp --multi-property
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED +\[main\.assertion\.1\]
// EXPECT: FAILED +\[main\.assertion\.2\]
// EXPECT: FAILED +\[main\.assertion\.3\]
// The sign operations keep the payload but not the whole word: a NaN's
// result can differ from the operand's bits, and the sign can be either.
extern float __VERIFIER_nondet_float(void);
extern void reach_error(void);
extern float fabsf(float);
typedef union { float f; unsigned u; } F;
int main(void) {
  float x = __VERIFIER_nondet_float();
  F bx = {x}, ba = {fabsf(x)}, bn = {-x};
  if (ba.u != bx.u) reach_error();          /* fails for a negative x */
  if (bn.u == (bx.u ^ 0x80000000u) && x != x && (bx.u & 0x400000u) == 0) reach_error(); /* a signalling NaN negated */
  if ((bx.u & 0x7fffffffu) > 0x7f800000u && (ba.u >> 31) == 0) reach_error(); /* fabs of a NaN has sign 0 */
  return 0;
}
