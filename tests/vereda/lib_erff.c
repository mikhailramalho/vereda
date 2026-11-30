// erff (C17 7.12.8.1, F.10.5.1) within one ulp of glibc's results, at the
// boundaries of fdlibm's intervals too; it keeps the sign of a zero, gives
// back a subnormal, and is +-1 from about 3.92 and at the infinities.
// Known values through volatile locals, then the neural-networks tasks'
// bounds for every nondet argument.
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern float erff(float);
extern float __VERIFIER_nondet_float(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
static int near(float r, float lo, float hi) { return r >= lo && r <= hi; }
int main(void) {
  volatile float half = 0.5f, one = 1, two = 2, three = 3, b1 = 0.84375f,
                 b2 = 1.25f, b3 = 2.857f;
  volatile float last = 0x1.f5a17p+1f, four = 4, e10 = 1e-10f, tiny = 0x1p-149f,
                 nz = -0.0f;
  volatile float inf = __builtin_inff(), nan = __builtin_nanf("");
  __VERIFIER_assert(near(erff(half), 0x1.0a7ef4p-1f, 0x1.0a7ef8p-1f));
  __VERIFIER_assert(near(erff(one), 0x1.af7678p-1f, 0x1.af767cp-1f));
  __VERIFIER_assert(near(erff(-one), -0x1.af767cp-1f, -0x1.af7678p-1f));
  __VERIFIER_assert(near(erff(two), 0x1.fd9aep-1f, 0x1.fd9ae4p-1f));
  __VERIFIER_assert(near(erff(three), 0x1.fffd18p-1f, 0x1.fffd1cp-1f));
  __VERIFIER_assert(near(erff(b1), 0x1.88d1ccp-1f, 0x1.88d1dp-1f));
  __VERIFIER_assert(near(erff(b2), 0x1.d8865cp-1f, 0x1.d8866p-1f));
  __VERIFIER_assert(near(erff(b3), 0x1.fff9p-1f, 0x1.fff904p-1f));
  __VERIFIER_assert(near(erff(e10), 0x1.f04432p-34f, 0x1.f04436p-34f));
  __VERIFIER_assert(near(erff(last), 0x1.fffffcp-1f, 1) && erff(four) == 1 &&
                    erff(-four) == -1);
  __VERIFIER_assert(erff(inf) == 1 && erff(-inf) == -1 && erff(tiny) == tiny);
  float r = erff(nz);
  __VERIFIER_assert(r == 0 && __builtin_signbit(r) && erff(nan) != erff(nan));

  float x = __VERIFIER_nondet_float();
  __VERIFIER_assume(x == x);
  float y = erff(x);
  __VERIFIER_assert(__builtin_isgreaterequal(y, -1.0f) &&
                    __builtin_islessequal(y, 1.0f));
  return 0;
}
