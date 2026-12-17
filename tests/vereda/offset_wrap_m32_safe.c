// RUN: -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
// At 32 bits, indices inside the array do not wrap.
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
int main(void) {
  int a[4][4] = {{5, 5, 5, 5}, {5, 5, 5, 5}, {5, 5, 5, 5}, {5, 5, 5, 5}};
  int i = __VERIFIER_nondet_int(), j = __VERIFIER_nondet_int();
  __VERIFIER_assume(i >= 0 && i < 4 && j >= 0 && j < 4);
  __VERIFIER_assert(a[i][j] == 5);
}
