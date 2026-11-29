// An element of int z[2][n] written twice shows both stores, in order
// (#311).
// EXPECT: (?s)^  z\[1\]\[2\] = 5;.*^  a = 5;.*^  z\[1\]\[2\] = 11;
// EXPECT: ^VERIFICATION FAILED$
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assert(int);

int main(void) {
  int k = __VERIFIER_nondet_int();
  int n = __VERIFIER_nondet_int();
  if (n < 3 || n > 4)
    return 0;
  int z[2][n];
  z[1][2] = k + 1;
  int a = z[1][2];
  z[1][2] = k + 7;
  __VERIFIER_assert(a != 5);
  return 0;
}
