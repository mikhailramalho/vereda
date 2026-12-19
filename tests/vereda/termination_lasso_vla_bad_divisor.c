// RUN: -m32 --property termination --max-k-step 9
// RUN: -m64 --property termination --max-k-step 9
// EXPECT: ^UNKNOWN$
// EXPECT-NOT: FALSE_TERMINATION
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n < 1 || n > 4)
    return 0;
  int a[n];
  a[0] = (-2147483647 - 1);
  int d = __VERIFIER_nondet_int();
  if (d < -1 || d > 0)
    return 0;
  while (a[0] % d == 0)
    a[0] = (-2147483647 - 1);
  return 0;
}
