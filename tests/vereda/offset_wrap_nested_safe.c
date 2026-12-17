// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Large row and column indices that cancel out are undefined; these do not.
extern long __VERIFIER_nondet_long(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
int main(void) {
  int a[4][4] = {{5, 5, 5, 5}, {5, 5, 5, 5}, {5, 5, 5, 5}, {5, 5, 5, 5}};
  long i = __VERIFIER_nondet_long(), j = __VERIFIER_nondet_long();
  __VERIFIER_assume(i >= 0 && i < 4 && j >= 0 && j < 4);
  __VERIFIER_assert(a[i][j] == 5);
}
