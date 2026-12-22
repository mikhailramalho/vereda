// RUN: -m32 --max-k-step 2 --termination --prune-const-writes
// RUN: -m64 --max-k-step 2 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: FAILED CHECK: non-termination
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n < 1 || n > 7)
    return 0;
  unsigned a[n];
  int i = __VERIFIER_nondet_int();
  if (i < 0 || i >= n)
    return 0;
  a[i] = __VERIFIER_nondet_int();
  while (a[i])
    a[i] += a[i];
  return 0;
}
