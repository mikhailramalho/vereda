// A program that never sets the rounding mode keeps its operations plain,
// rounding to nearest, with no read of the mode (#524).
// RUN: --dump-smt-only
// EXPECT: \(fp\.add RNE
// EXPECT: \(fp\.div RNE
// EXPECT-NOT: RTZ|RTN|RTP|RNA
extern float __VERIFIER_nondet_float(void);
extern void __VERIFIER_assert(int);

int main(void) {
  float a = __VERIFIER_nondet_float(), b = __VERIFIER_nondet_float();
  __VERIFIER_assert(a + b != 0x1.000002p+0f || a / b != 3.0f);
  return 0;
}
