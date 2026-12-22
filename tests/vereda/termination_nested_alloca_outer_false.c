// RUN: -m32 --max-k-step 2 --termination --prune-const-writes
// RUN: -m64 --max-k-step 2 --termination --prune-const-writes
// EXPECT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
extern int __VERIFIER_nondet_int(void);
#ifdef SANITIZER_TEST
int __VERIFIER_nondet_int(void) { return 7; }
#endif
int main(void) {
  int *x = __builtin_alloca(sizeof(int));
  int *y = __builtin_alloca(sizeof(int));
  int *count = __builtin_alloca(sizeof(int));
  *x = __VERIFIER_nondet_int();
  *y = __VERIFIER_nondet_int();
  *count = 0;
  while (*x == *y && *x > 0) {
    while (*y > 0) {
      --*x;
      --*y;
      ++*count;
    }
    // Keep the infinite control defined even after arbitrarily many resets.
    *count = 0;
    *x = 7;
    *y = 7;
  }
  return 0;
}
