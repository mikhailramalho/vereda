// EXPECT: ^VERIFICATION FAILED$
// The claim reads the bits of a computed float.
extern float __VERIFIER_nondet_float(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
int main(void) {
  union {
    float f;
    unsigned u;
  } v;
  v.f = __VERIFIER_nondet_float();
  __VERIFIER_assume(v.f >= 1.0f && v.f <= 2.0f);
  v.f = v.f * v.f * 0.5f;
  __VERIFIER_assert(v.u != 0x3f000000u);
  return 0;
}
