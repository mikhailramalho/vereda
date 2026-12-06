// A symbolic choice keeps the table selection and polynomial in the
// formula. Each input has glibc's exact result; the old model differs.
// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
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
  unsigned expected = i == 0 ? 0xc2a14b88 : i == 1 ? 0xc299b8d7 : 0xc28ba56a;
  __VERIFIER_assert(r.u == expected);
  return 0;
}
