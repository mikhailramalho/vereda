// RUN: -m32 --property termination --max-k-step 2
// RUN: -m64 --property termination --max-k-step 2
// EXPECT: ^TRUE$
// EXPECT-NOT: FALSE_TERMINATION
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n < 1 || n > 7)
    return 0;
  unsigned a[n];
  int i = __VERIFIER_nondet_int();
  if (i < 0 || i >= n)
    return 0;
  a[i] = __VERIFIER_nondet_int();
  while (a[i])
    a[i] += a[i];
  return 0;
}
