// RUN: -m32 --max-k-step 9 --termination --prune-const-writes
// RUN: -m64 --max-k-step 9 --termination --prune-const-writes
// EXPECT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
// EXPECT-NOT: FAILED CHECK: non-termination
extern int __VERIFIER_nondet_int(void);
int *escaped;
int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n < 1 || n > 6)
    return 0;
  int a[n];
  a[0] = 1;
  escaped = a;
  while (a[0])
    a[0] = 1;
  return 0;
}
