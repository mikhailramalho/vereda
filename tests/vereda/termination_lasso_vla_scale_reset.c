// RUN: -m32 --property termination --max-k-step 9
// RUN: -m64 --property termination --max-k-step 9
// EXPECT: ^FALSE_TERMINATION$
// EXPECT: repeated loop-header state
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n < 1 || n > 7)
    return 0;
  unsigned a[n];
  a[0] = 1;
  while (a[0]) {
    a[0] += a[0];
    if (a[0] == 2)
      a[0] = 1;
  }
  return 0;
}
