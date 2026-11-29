// A store to int z[2][m][n] counts each inner index with its own length
// (m 3..4, n 5..6, apart), as ESBMC 8.8 prints z[1][2][4] (#311).
// EXPECT: ^  z\[1\]\[2\]\[4\] = 5;
// EXPECT: ^VERIFICATION FAILED$
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assert(int);

int main(void) {
  int k = __VERIFIER_nondet_int();
  int m = __VERIFIER_nondet_int();
  int n = __VERIFIER_nondet_int();
  if (m < 3 || m > 4 || n < 5 || n > 6)
    return 0;
  int z[2][m][n];
  z[1][2][4] = k + 1;
  __VERIFIER_assert(z[1][2][4] != 5);
  return 0;
}
