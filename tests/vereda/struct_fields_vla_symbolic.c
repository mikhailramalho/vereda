// A field of a struct VLA element at a nondet index, then the same field at
// a constant index that may be the same element (#575).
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
  unsigned i = __VERIFIER_nondet_uint(), j = __VERIFIER_nondet_uint();
  __VERIFIER_assume(i < 2 && j < n);
  z[i][j].a = 5;
  z[i][j].b = i + j;
  z[1][2].b = 7;
  __VERIFIER_assert(z[i][j].a == 5);
  __VERIFIER_assert(z[i][j].b == (i == 1 && j == 2 ? 7 : i + j));
  return 0;
}
