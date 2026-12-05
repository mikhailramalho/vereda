// An adjusted subnormal exponent can have NaN-shaped integer bits.
// Keep those bits integer until constructing the real reduced argument;
// the native FP encoding can lose NaN payloads through a floating PHI.
// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern float logf(float);
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
int main(void) {
  volatile union { unsigned u; float f; } fixed = {.u = 0x00200300};
  union { unsigned u; float f; } exact = {.f = logf(fixed.f)};
  __VERIFIER_assert(exact.u == 0xc2b171e8);
  unsigned bits = __VERIFIER_nondet_uint();
  __VERIFIER_assume(bits == 0x00200300 || bits == 0x3f000000);
  volatile union { unsigned u; float f; } x = {.u = bits};
  union { unsigned u; float f; } y = {.f = logf(x.f)};
  __VERIFIER_assert(y.f < 0);
  __VERIFIER_assert(y.u == (bits == 0x00200300 ? 0xc2b171e8 : 0xbf317218));
  return 0;
}
