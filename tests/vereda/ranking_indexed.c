// RUN: -m32 --property termination --max-k-step 1
// RUN: -m64 --property termination --max-k-step 1
// RUN: -m32 -DREVERSE --property termination --max-k-step 1
// RUN: -m64 -DREVERSE --property termination --max-k-step 1
// EXPECT: ^TRUE$
// Advance the index (including one past the end) or decrease the
// selected cell through an alias. The array has no uniform bound.
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int a[37];
  for (int i = 0; i < 37; ++i)
    a[i] = __VERIFIER_nondet_int();
#ifdef REVERSE
  int k = 36;
  while (k >= 0 && a[k] >= 0) {
    int *p = &a[k];
    if (__VERIFIER_nondet_int())
      --k;
#else
  int k = 0;
  while (k < 37 && a[k] >= 0) {
    int *p = &a[k];
    if (__VERIFIER_nondet_int())
      ++k;
#endif
    else
      --*p;
  }
}
