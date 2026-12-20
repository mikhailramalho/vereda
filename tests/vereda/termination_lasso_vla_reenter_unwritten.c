// RUN: -m32 --property termination --max-k-step 9
// RUN: -m64 --property termination --max-k-step 9
// EXPECT: ^UNKNOWN$
// EXPECT-NOT: FALSE_TERMINATION
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n < 1 || n > 8)
    return 0;
  int first = 1;
  while (1) {
    int a[n];
    if (first)
      a[n - 1] = 1;
    first = 0;
    if (!a[n - 1])
      break;
  }
  return 0;
}
