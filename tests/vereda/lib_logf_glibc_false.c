// The old value is correct for neither of the first two choices. The
// third choice keeps the assertion true, so it is not uniformly false.
// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION FAILED$
extern float logf(float);
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
int main(void) {
  unsigned i = __VERIFIER_nondet_uint();
  __VERIFIER_assume(i < 3);
  volatile union { unsigned u; float f; } x = {.u =
      i == 0 ? 0x0548e226 : i == 1 ? 0x080a6dc3 : 0x0d19faab};
  union { unsigned u; float f; } r = {.f = logf(x.f)};
  unsigned expected = i == 0 ? 0xc2a14b89 : i == 1 ? 0xc299b8d6 : 0xc28ba56a;
  __VERIFIER_assert(r.u == expected);
  return 0;
}
