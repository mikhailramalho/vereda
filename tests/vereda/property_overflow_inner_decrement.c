// RUN: --property-file %S/properties/no-overflow.prp --incremental-bmc --k-induction --max-k-step 4
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: ^TRUE$
// The inner j - 1 holds because j starts at 1 and its increment is checked.
// LVI proves that only when asked at that check first: CVP asks at the inner
// header first, caches its cycle as unbounded and leaves the check (#1410).
#ifdef NATIVE
int __VERIFIER_nondet_int(void) { return 5; }
#else
extern int __VERIFIER_nondet_int(void);
#endif
static void sort(int *a, int n) {
  for (int i = n - 1; i >= 0; i--)
    for (int j = 1; j <= i; j++)
      if (a[j - 1] > a[j]) {
        int t = a[j - 1];
        a[j - 1] = a[j];
        a[j] = t;
      }
}
int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n < 1)
    n = 1;
  int a[n];
  sort(a, n);
  return 0;
}
