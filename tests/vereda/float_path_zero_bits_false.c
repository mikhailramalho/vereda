// RUN: --unwind 1
// RUN: --unwind 1 --fp2bv
// EXPECT: ^VERIFICATION FAILED$
// Numeric equality to zero must preserve the possibility of negative zero.
extern float __VERIFIER_nondet_float(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
int main(void) {
  float x = __VERIFIER_nondet_float();
  __VERIFIER_assume(x == 0.0f);
  unsigned bits;
  __builtin_memcpy(&bits, &x, sizeof(bits));
  __VERIFIER_assert(bits == 0);
}
