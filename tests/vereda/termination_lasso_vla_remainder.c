// RUN: -m32 -DTYPE=int --property termination --max-k-step 9
// RUN: -m64 -DTYPE=int --property termination --max-k-step 9
// RUN: -m32 -DTYPE=unsigned --property termination --max-k-step 9
// RUN: -m64 -DTYPE=unsigned --property termination --max-k-step 9
// EXPECT: ^FALSE_TERMINATION$
// EXPECT: repeated loop-header state
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n < 3 || n > 6)
    return 0;
  int a[n];
  for (int i = 0; i < n; ++i)
    a[i] = 1;
  TYPE i = 0;
  while (a[i])
    i = (i + 1) % n;
  return 0;
}
