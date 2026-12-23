// RUN: -m32 --property termination --max-k-step 3
// RUN: -m64 --property termination --max-k-step 3
// RUN: -m32 -DRESET --property termination --max-k-step 3
// RUN: -m64 -DRESET --property termination --max-k-step 3
// RUN: -m32 -DNEGATIVE --property termination --max-k-step 3
// RUN: -m64 -DNEGATIVE --property termination --max-k-step 3
// EXPECT: ^VERIFICATION (UNKNOWN|FAILED)
// EXPECT-NOT: ^TRUE$
// The old cell falls, but the next cell is always reset to one. Reading
// the old address at post would incorrectly prove descent.
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int a[2] = {1, 1};
  int k = 0;
#ifdef NEGATIVE
  while (k < 1 && a[k + 1] > 0) {
    --a[k + 1];
    if (__VERIFIER_nondet_int()) {
      k = -1;
      a[0] = 1;
    }
  }
#else
  while (k < 2 && a[k] > 0) {
    int *p = &a[k];
    --*p;
#ifdef RESET
    if (__VERIFIER_nondet_int())
      ++k;
    else
      a[k] = 1;
#else
    k = 1 - k;
    a[k] = 1;
#endif
  }
#endif
}
