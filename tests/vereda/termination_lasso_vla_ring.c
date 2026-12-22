// RUN: -m32 -DLENGTH=3 --max-k-step 9 --termination --prune-const-writes
// RUN: -m64 -DLENGTH=3 --max-k-step 9 --termination --prune-const-writes
// RUN: -m32 -DLENGTH=8 --max-k-step 9 --termination --prune-const-writes
// RUN: -m64 -DLENGTH=8 --max-k-step 9 --termination --prune-const-writes
// EXPECT: ^FAILED CHECK: non-termination$
// EXPECT: repeated loop-header state
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n != LENGTH)
    return 0;
  int a[n];
  for (int i = 0; i < n; ++i)
    a[i] = i + 1 == n ? 0 : i + 1;
  int i = 0;
  while (i >= 0 && i < n)
    i = a[i];
  return 0;
}
