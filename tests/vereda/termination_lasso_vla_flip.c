// RUN: -m32 --max-k-step 9 --termination --prune-const-writes
// RUN: -m64 --max-k-step 9 --termination --prune-const-writes
// EXPECT: ^FAILED CHECK: non-termination$
// EXPECT: repeated loop-header state
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n < 2 || n > 7)
    return 0;
  int a[n];
  a[0] = 1;
  a[n - 1] = 0;
  int i = 0;
  while (i >= 0 && i < n) {
    int next = a[i] > 0 ? n - 1 : 0;
    a[i] ^= 1;
    i = next;
  }
  return 0;
}
