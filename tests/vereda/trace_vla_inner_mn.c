// Stores to int z[m][n], both lengths nondet, in ranges apart (m 2..3,
// n 4..5) so that a length taken from m gives other indices (#311).
// EXPECT: ^  z\[1\]\[3\] = 5;
// EXPECT: ^  z\[0\]\[1\] = 6;
// EXPECT: ^VERIFICATION FAILED$
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assert(int);

int main(void) {
  int k = __VERIFIER_nondet_int();
  int m = __VERIFIER_nondet_int();
  int n = __VERIFIER_nondet_int();
  if (m < 2 || m > 3 || n < 4 || n > 5)
    return 0;
  int z[m][n];
  z[1][3] = k + 1;
  z[0][1] = k + 2;
  __VERIFIER_assert(z[1][3] != 5);
  return 0;
}
