// RUN: -m32 --property termination --max-k-step 9
// RUN: -m64 --property termination --max-k-step 9
// EXPECT: ^TRUE$
// EXPECT-NOT: FALSE_TERMINATION
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n < 1 || n > 6)
    return 0;
  int i = 0;
  while (1) {
    int a[n];
    a[0] = ++i;
    if (a[0] == n)
      break;
  }
  return 0;
}
