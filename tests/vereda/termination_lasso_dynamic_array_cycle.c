// RUN: -m32 --property termination --max-k-step 4
// RUN: -m64 --property termination --max-k-step 4
// EXPECT: ^FALSE_TERMINATION$
// EXPECT: repeated loop-header state
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n < 1)
    n = 1;
  int *a = __builtin_alloca(n * sizeof(int));
  if (!a)
    return 0;
  for (int i = 0; i < n; ++i)
    a[i] = __VERIFIER_nondet_int();
  int i = 0;
  while (i >= 0 && i < n)
    i += a[i] < 0 ? -1 : 1;
  return 0;
}
