// RUN: -m32 --property termination --max-k-step 9
// RUN: -m64 --property termination --max-k-step 9
// EXPECT: ^UNKNOWN$
// EXPECT-NOT: FALSE_TERMINATION
extern int __VERIFIER_nondet_int(void);
int *escaped;
int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n < 1 || n > 6)
    return 0;
  int a[n];
  a[0] = 1;
  escaped = a;
  while (a[0])
    a[0] = 1;
  return 0;
}
