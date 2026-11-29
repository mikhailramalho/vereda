// A store to int z[2][n] at nondet indices shows the indices the model
// picked (#311). ESBMC 8.8 prints no line for this store.
// EXPECT: ^  z\[1\]\[2\] = 9;
// EXPECT: ^VERIFICATION FAILED$
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assert(int);

int main(void) {
  int n = __VERIFIER_nondet_int();
  int i = __VERIFIER_nondet_int();
  int j = __VERIFIER_nondet_int();
  if (n < 3 || n > 4 || i < 0 || i > 1 || j < 0 || j >= n)
    return 0;
  int z[2][n];
  z[i][j] = 9;
  __VERIFIER_assert(i != 1 || j != 2);
  return 0;
}
