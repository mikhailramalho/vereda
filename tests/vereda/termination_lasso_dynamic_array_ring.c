// RUN: -m32 -DLENGTH=1 --property termination --max-k-step 9
// RUN: -m64 -DLENGTH=1 --property termination --max-k-step 9
// RUN: -m32 -DLENGTH=2 --property termination --max-k-step 9
// RUN: -m64 -DLENGTH=2 --property termination --max-k-step 9
// RUN: -m32 -DLENGTH=3 --property termination --max-k-step 9
// RUN: -m64 -DLENGTH=3 --property termination --max-k-step 9
// RUN: -m32 -DLENGTH=4 --property termination --max-k-step 9
// RUN: -m64 -DLENGTH=4 --property termination --max-k-step 9
// RUN: -m32 -DLENGTH=5 --property termination --max-k-step 9
// RUN: -m64 -DLENGTH=5 --property termination --max-k-step 9
// RUN: -m32 -DLENGTH=6 --property termination --max-k-step 9
// RUN: -m64 -DLENGTH=6 --property termination --max-k-step 9
// RUN: -m32 -DLENGTH=7 --property termination --max-k-step 9
// RUN: -m64 -DLENGTH=7 --property termination --max-k-step 9
// RUN: -m32 -DLENGTH=8 --property termination --max-k-step 9
// RUN: -m64 -DLENGTH=8 --property termination --max-k-step 9
// EXPECT: ^FALSE_TERMINATION$
// EXPECT: repeated loop-header state
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n != LENGTH)
    return 0;
  int *a = __builtin_alloca(n * sizeof(int));
  for (int i = 0; i < n; ++i)
    a[i] = i + 1 == n ? 0 : i + 1;
  int i = 0;
  while (i >= 0 && i < n)
    i = a[i];
  return 0;
}
