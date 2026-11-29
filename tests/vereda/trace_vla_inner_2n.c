// Stores to int z[2][n] show with both indices, the inner one counted with
// the length n took (3 or 4, never the outer 2), as ESBMC 8.8 prints them
// (#311).
// EXPECT: ^  z\[0\]\[2\] = 5;
// EXPECT: ^  z\[1\]\[1\] = 6;
// EXPECT: ^VERIFICATION FAILED$
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assert(int);

int main(void) {
  int k = __VERIFIER_nondet_int();
  int n = __VERIFIER_nondet_int();
  if (n < 3 || n > 4)
    return 0;
  int z[2][n];
  z[0][2] = k + 1;
  z[1][1] = k + 2;
  __VERIFIER_assert(z[0][2] != 5);
  return 0;
}
