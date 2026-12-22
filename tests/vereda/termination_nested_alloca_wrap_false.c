// RUN: -m32 --max-k-step 2 --termination --prune-const-writes
// RUN: -m64 --max-k-step 2 --termination --prune-const-writes
// EXPECT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// The inner loop stops at INT_MAX without overflowing, so n becomes
// INT_MAX - 1 and the outer loop never ends for a positive n.
extern int __VERIFIER_nondet_int(void);
#ifdef SANITIZER_TEST
int __VERIFIER_nondet_int(void) { return 7; }
#endif
int main(void) {
  int n = __VERIFIER_nondet_int();
  while (n > 0) {
    int *c = __builtin_alloca(sizeof(int));
    *c = n;
    while (*c < 2147483647) ++*c;
    n = *c - 1;
  }
  return 0;
}
