// RUN: -m32 --max-k-step 9 --termination --prune-const-writes
// RUN: -m64 --max-k-step 9 --termination --prune-const-writes
// EXPECT: ^FAILED CHECK: non-termination$
// EXPECT: repeated loop-header state
extern int __VERIFIER_nondet_int(void);
int main(void) {
  while (1) {
    int n = __VERIFIER_nondet_int();
    if (n < 1 || n > 8)
      break;
    int a[n];
    a[n - 1] = __VERIFIER_nondet_int();
    if (a[n - 1])
      break;
  }
  return 0;
}
