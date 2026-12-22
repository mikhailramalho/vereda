// RUN: -m32 -DTYPE=int --max-k-step 9 --termination --prune-const-writes
// RUN: -m64 -DTYPE=int --max-k-step 9 --termination --prune-const-writes
// RUN: -m32 -DTYPE=unsigned --max-k-step 9 --termination --prune-const-writes
// RUN: -m64 -DTYPE=unsigned --max-k-step 9 --termination --prune-const-writes
// EXPECT: ^FAILED CHECK: non-termination$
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
