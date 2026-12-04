// Each assertion fails at one of the three floats it is under, where
// glibc's expf gives the value it excludes: the largest finite result, the
// smallest subnormal one and the float after 1. A model that rounded
// differently there, or bounded its result more tightly than glibc's, would
// prove them.
// RUN: --multi-property
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: Properties: 3 checked, 0 passed, 3 failed
extern float expf(float);
extern float __VERIFIER_nondet_float(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
int main(void) {
  float x = __VERIFIER_nondet_float();
  if (x >= 0x1.62e42cp6f && x <= 0x1.62e430p6f)
    __VERIFIER_assert(expf(x) != 0x1.ffff08p+127f);
  if (x >= -0x1.9fe36ap6f && x <= -0x1.9fe366p6f)
    __VERIFIER_assert(expf(x) != 0x1p-149f);
  if (x >= 0x1.fffffep-25f && x <= 0x1.000002p-24f)
    __VERIFIER_assert(expf(x) != 0x1.000002p+0f);
  return 0;
}
