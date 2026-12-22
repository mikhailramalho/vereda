// RUN: -m32 -DLENGTH=1 --max-k-step 9 --termination --prune-const-writes
// RUN: -m64 -DLENGTH=1 --max-k-step 9 --termination --prune-const-writes
// RUN: -m32 -DLENGTH=2 --max-k-step 9 --termination --prune-const-writes
// RUN: -m64 -DLENGTH=2 --max-k-step 9 --termination --prune-const-writes
// RUN: -m32 -DLENGTH=3 --max-k-step 9 --termination --prune-const-writes
// RUN: -m64 -DLENGTH=3 --max-k-step 9 --termination --prune-const-writes
// RUN: -m32 -DLENGTH=4 --max-k-step 9 --termination --prune-const-writes
// RUN: -m64 -DLENGTH=4 --max-k-step 9 --termination --prune-const-writes
// RUN: -m32 -DLENGTH=5 --max-k-step 9 --termination --prune-const-writes
// RUN: -m64 -DLENGTH=5 --max-k-step 9 --termination --prune-const-writes
// RUN: -m32 -DLENGTH=6 --max-k-step 9 --termination --prune-const-writes
// RUN: -m64 -DLENGTH=6 --max-k-step 9 --termination --prune-const-writes
// RUN: -m32 -DLENGTH=7 --max-k-step 9 --termination --prune-const-writes
// RUN: -m64 -DLENGTH=7 --max-k-step 9 --termination --prune-const-writes
// RUN: -m32 -DLENGTH=8 --max-k-step 9 --termination --prune-const-writes
// RUN: -m64 -DLENGTH=8 --max-k-step 9 --termination --prune-const-writes
// EXPECT: ^FAILED CHECK: non-termination$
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
