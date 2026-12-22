// RUN: -m32 --max-k-step 1 -DSTEP=1 --termination --prune-const-writes
// RUN: -m64 --max-k-step 1 -DSTEP=1 --termination --prune-const-writes
// RUN: -m32 --max-k-step 1 -DSTEP=3 --termination --prune-const-writes
// RUN: -m64 --max-k-step 1 -DSTEP=3 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The guarded caller excludes INT_MIN on entry. Subsequent descending
// steps never start from INT_MIN, so the inner bound cannot be INT_MAX.
extern int __VERIFIER_nondet_int(void);

static void scan(int *a, int n) {
  for (int i = n - 1; i >= 0; --i)
    for (int j = 1; j <= i; j += STEP)
      if (a[j - 1] > a[j]) {
        int t = a[j];
        a[j] = a[j - 1];
        a[j - 1] = t;
      }
}

int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n < 1 || n > 1000)
    n = 1;
  int a[1000] = {0};
  scan(a, n);
  return 0;
}
