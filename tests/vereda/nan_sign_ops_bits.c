// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// fabs, fneg and copysign act on the sign bit only, NaN or not (IEEE 754
// 5.5.1): their results' bits are the operand's with the sign changed, also
// for a NaN, whose bits are otherwise any NaN's (#599).
extern float __VERIFIER_nondet_float(void);
extern double __VERIFIER_nondet_double(void);
extern void reach_error(void);
extern float fabsf(float);
extern float copysignf(float, float);
extern double copysign(double, double);
typedef union { float f; unsigned u; } F;
typedef union { double d; unsigned long long u; } D;
int main(void) {
  float x = __VERIFIER_nondet_float(), s = __VERIFIER_nondet_float();
  F bx = {x}, ba = {fabsf(x)}, bn = {-x}, bc = {copysignf(x, s)}, bs = {s};
  if (ba.u != (bx.u & 0x7fffffffu)) reach_error();
  if (bn.u != (bx.u ^ 0x80000000u)) reach_error();
  if (bc.u != ((bx.u & 0x7fffffffu) | (bs.u & 0x80000000u))) reach_error();
  double y = __VERIFIER_nondet_double(), t = __VERIFIER_nondet_double();
  D by = {y}, bt = {t}, bd = {copysign(-y, t)};
  if (bd.u != ((by.u & 0x7fffffffffffffffull) | (bt.u & 0x8000000000000000ull))) reach_error();
  return 0;
}
