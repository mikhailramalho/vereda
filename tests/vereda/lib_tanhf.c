// tanhf and atanhf (C17 7.12.5.6, 7.12.5.3, F.10.2) within one ulp of
// glibc's results; both keep the sign of a zero and give back a
// subnormal, tanhf is +-1 from about 9.01 and at the infinities, atanhf
// +-inf at +-1 and NaN past them. Known values through volatile locals,
// then the neural-networks tasks' bounds for every nondet argument.
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern float tanhf(float);
extern float atanhf(float);
extern float __VERIFIER_nondet_float(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
static int near(float r, float lo, float hi) { return r >= lo && r <= hi; }
int main(void) {
  volatile float half = 0.5f, milli = 1e-3f, three = 3, nine = 9,
                 sat = 0x1.205966p+3f, ten = 10;
  volatile float almost = 0.999f, below1 = 0x1.fffffep-1f, one = 1, two = 2,
                 tiny = 0x1p-149f;
  volatile float nz = -0.0f, inf = __builtin_inff(), nan = __builtin_nanf("");
  __VERIFIER_assert(near(tanhf(half), 0x1.d9353cp-2f, 0x1.d9354p-2f));
  __VERIFIER_assert(near(tanhf(-half), -0x1.d9354p-2f, -0x1.d9353cp-2f));
  __VERIFIER_assert(near(tanhf(milli), 0x1.0624d6p-10f, 0x1.0624dap-10f));
  __VERIFIER_assert(near(tanhf(three), 0x1.fd77dp-1f, 0x1.fd77d4p-1f));
  __VERIFIER_assert(near(tanhf(nine), 0x1.fffffcp-1f, 1) &&
                    near(tanhf(sat), 0x1.fffffcp-1f, 1));
  __VERIFIER_assert(tanhf(ten) == 1 && tanhf(-ten) == -1 && tanhf(inf) == 1 &&
                    tanhf(-inf) == -1);
  float r = tanhf(nz);
  __VERIFIER_assert(r == 0 && __builtin_signbit(r) && tanhf(tiny) == tiny &&
                    tanhf(-tiny) == -tiny);
  __VERIFIER_assert(tanhf(nan) != tanhf(nan));
  __VERIFIER_assert(near(atanhf(half), 0x1.193ea6p-1f, 0x1.193eaap-1f));
  __VERIFIER_assert(near(atanhf(-half), -0x1.193eaap-1f, -0x1.193ea6p-1f));
  __VERIFIER_assert(near(atanhf(almost), 0x1.e66d32p+1f, 0x1.e66d36p+1f));
  __VERIFIER_assert(near(atanhf(milli), 0x1.0624e2p-10f, 0x1.0624e6p-10f));
  __VERIFIER_assert(near(atanhf(below1), 0x1.154244p+3f, 0x1.154248p+3f));
  __VERIFIER_assert(atanhf(one) == inf && atanhf(-one) == -inf &&
                    atanhf(tiny) == tiny);
  r = atanhf(nz);
  __VERIFIER_assert(r == 0 && __builtin_signbit(r) &&
                    atanhf(two) != atanhf(two));
  __VERIFIER_assert(atanhf(-inf) != atanhf(-inf) && atanhf(nan) != atanhf(nan));

  float x = __VERIFIER_nondet_float();
  __VERIFIER_assume(x == x);
  float y = tanhf(x);
  __VERIFIER_assert(__builtin_isgreaterequal(y, -1.0f) &&
                    __builtin_islessequal(y, 1.0f));
  return 0;
}
