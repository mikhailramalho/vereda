// RUN: -m32 --max-k-step 9 --termination --prune-const-writes
// RUN: -m64 --max-k-step 9 --termination --prune-const-writes
// EXPECT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
// EXPECT-NOT: FAILED CHECK: non-termination
extern int __VERIFIER_nondet_int(void);
struct entry { int value; int next; };
int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n <= 0 || n > 6)
    return 0;
  struct entry a[n];
  a[n - 1].value = 1;
  while (a[n - 1].next == 0)
    a[n - 1].value = 1;
  return 0;
}
