// sinf and cosf (C17 7.12.4.6, 7.12.4.5, F.10.1) within one ulp of
// glibc's results, also near multiples of pi/2 and for arguments up to the
// largest float, which need an exact reduction; sinf keeps the sign of a
// zero and gives back a subnormal, and both give NaN for an infinity.
// Known values through volatile locals, then the neural-networks tasks'
// bounds for every finite nondet argument.
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern float sinf(float);
extern float cosf(float);
extern float __VERIFIER_nondet_float(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
static int near(float r, float lo, float hi) { return r >= lo && r <= hi; }
int main(void) {
  volatile float one = 1, half = 0.5f, three = 3, hundred = 100, mega = 1e6f,
                 e30 = 1e30f;
  volatile float max = 0x1.fffffep127f, pi2 = 0x1.921fb6p+0f,
                 pi = 0x1.921fb6p+1f;
  volatile float edge = 0x1.6a09e6p-12f, tiny = 0x1p-149f, nz = -0.0f;
  volatile float inf = __builtin_inff(), nan = __builtin_nanf("");
  __VERIFIER_assert(near(sinf(one), 0x1.aed546p-1f, 0x1.aed54ap-1f));
  __VERIFIER_assert(near(sinf(-one), -0x1.aed54ap-1f, -0x1.aed546p-1f));
  __VERIFIER_assert(near(cosf(one), 0x1.14a27ep-1f, 0x1.14a282p-1f));
  __VERIFIER_assert(near(cosf(-one), 0x1.14a27ep-1f, 0x1.14a282p-1f));
  __VERIFIER_assert(near(sinf(half), 0x1.eaee86p-2f, 0x1.eaee8ap-2f));
  __VERIFIER_assert(near(cosf(half), 0x1.c1527ep-1f, 0x1.c15282p-1f));
  __VERIFIER_assert(near(sinf(three), 0x1.210384p-3f, 0x1.210388p-3f));
  __VERIFIER_assert(near(cosf(three), -0x1.fae04ep-1f, -0x1.fae04ap-1f));
  __VERIFIER_assert(near(sinf(hundred), -0x1.03425ep-1f, -0x1.03425ap-1f));
  __VERIFIER_assert(near(cosf(hundred), 0x1.b981dap-1f, 0x1.b981dep-1f));
  __VERIFIER_assert(near(sinf(mega), -0x1.6664b4p-2f, -0x1.6664bp-2f));
  __VERIFIER_assert(near(cosf(mega), 0x1.df9df8p-1f, 0x1.df9dfcp-1f));
  __VERIFIER_assert(near(sinf(e30), -0x1.951362p-1f, -0x1.95135ep-1f));
  __VERIFIER_assert(near(cosf(e30), -0x1.392446p-1f, -0x1.392442p-1f));
  __VERIFIER_assert(near(sinf(max), -0x1.0b3368p-1f, -0x1.0b3364p-1f));
  __VERIFIER_assert(near(cosf(max), 0x1.b4bf2ap-1f, 0x1.b4bf2ep-1f));
  __VERIFIER_assert(near(sinf(pi2), 0x1.fffffep-1f, 1));
  __VERIFIER_assert(near(cosf(pi2), -0x1.777a5ep-25f, -0x1.777a5ap-25f));
  __VERIFIER_assert(near(sinf(pi), -0x1.777a5ep-24f, -0x1.777a5ap-24f));
  __VERIFIER_assert(near(cosf(pi), -1, -0x1.fffffep-1f));
  __VERIFIER_assert(near(cosf(edge), 0x1.fffffcp-1f, 1) && cosf(tiny) == 1);
  float r = sinf(nz);
  __VERIFIER_assert(r == 0 && __builtin_signbit(r) && sinf(tiny) == tiny &&
                    cosf(nz) == 1);
  __VERIFIER_assert(sinf(inf) != sinf(inf) && cosf(-inf) != cosf(-inf));
  __VERIFIER_assert(sinf(nan) != sinf(nan) && cosf(nan) != cosf(nan));

  float x = __VERIFIER_nondet_float();
  __VERIFIER_assume(x == x && x != __builtin_inff() && x != -__builtin_inff());
  __VERIFIER_assert(__builtin_isgreaterequal(sinf(x), -1.0f));
  __VERIFIER_assert(__builtin_islessequal(cosf(x), 1.0f));
  return 0;
}
