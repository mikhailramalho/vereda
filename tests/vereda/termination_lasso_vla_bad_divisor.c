// RUN: -m32 --max-k-step 9 --termination --prune-const-writes
// RUN: -m64 --max-k-step 9 --termination --prune-const-writes
// EXPECT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
// EXPECT-NOT: FAILED CHECK: non-termination
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n < 1 || n > 4)
    return 0;
  int a[n];
  a[0] = (-2147483647 - 1);
  int d = __VERIFIER_nondet_int();
  if (d < -1 || d > 0)
    return 0;
  while (a[0] % d == 0)
    a[0] = (-2147483647 - 1);
  return 0;
}
