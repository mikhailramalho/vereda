// A two-dimensional struct VLA of nondet sizes written in a loop at a
// constant column, so each offset (k * n * 8 + 20) holds the column in its
// constant (#575).
// RUN: --unwind 4
// RUN: --unwind 4 -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
struct S { int a, b; };
int main(void) {
  int m = __VERIFIER_nondet_uint(), n = __VERIFIER_nondet_uint();
  __VERIFIER_assume(m > 0 && m <= 3 && n >= 3 && n <= 4);
  struct S z[m][n];
  z[0][1].b = 50;
  for (int k = 0; k < m; ++k) {
    z[k][2].a = k;
    z[k][2].b = 2 * k;
  }
  int i = __VERIFIER_nondet_uint();
  __VERIFIER_assume(i >= 0 && i < m);
  __VERIFIER_assert(z[i][2].a == i);
  __VERIFIER_assert(z[i][2].b == 2 * i);
  __VERIFIER_assert(z[0][1].b == 50);
  return 0;
}
