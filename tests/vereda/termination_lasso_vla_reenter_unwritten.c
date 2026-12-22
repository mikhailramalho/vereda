// RUN: -m32 --max-k-step 9 --termination --prune-const-writes
// RUN: -m64 --max-k-step 9 --termination --prune-const-writes
// EXPECT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
// EXPECT-NOT: FAILED CHECK: non-termination
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n < 1 || n > 8)
    return 0;
  int first = 1;
  while (1) {
    int a[n];
    if (first)
      a[n - 1] = 1;
    first = 0;
    if (!a[n - 1])
      break;
  }
  return 0;
}
