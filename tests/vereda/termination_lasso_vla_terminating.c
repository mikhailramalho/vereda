// RUN: -m32 --max-k-step 9 --termination --prune-const-writes
// RUN: -m64 --max-k-step 9 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: FAILED CHECK: non-termination
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n < 2 || n > 5)
    return 0;
  int a[n];
  for (int i = 0; i < n; ++i)
    a[i] = 1;
  int i = 0;
  while (a[i]) {
    a[i] = 0;
    i = (i + 1) % n;
  }
  return 0;
}
