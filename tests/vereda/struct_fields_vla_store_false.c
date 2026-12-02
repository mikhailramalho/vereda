// A store into a field of a struct VLA element at a constant index, whose
// offset (n * 8 + 20) hides the field in its constant part (#575).
// RUN:
// RUN: -m32
// EXPECT: ^VERIFICATION FAILED$
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
struct S { int a, b; };
int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  __VERIFIER_assume(n >= 3 && n <= 4);
  struct S z[2][n];
  z[1][2].b = 7;
  __VERIFIER_assert(z[1][2].b != 7);
  return 0;
}
