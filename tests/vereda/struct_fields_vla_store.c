// Stores into fields of struct VLA elements at constant indices land in
// their own field and element: the neighbouring field, the elements before
// and the one a row before keep their values (#575).
// RUN:
// RUN: -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
struct S { int a, b; };
int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  __VERIFIER_assume(n >= 3 && n <= 4);
  struct S z[2][n];
  z[1][2].a = 5;
  z[1][1].b = 6;
  z[0][2].b = 9;
  z[1][2].b = 7;
  __VERIFIER_assert(z[1][2].b == 7);
  __VERIFIER_assert(z[1][2].a == 5);
  __VERIFIER_assert(z[1][1].b == 6);
  __VERIFIER_assert(z[0][2].b == 9);
  return 0;
}
