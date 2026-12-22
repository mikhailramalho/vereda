// RUN: -m32 --max-k-step 9 --termination --prune-const-writes
// RUN: -m64 --max-k-step 9 --termination --prune-const-writes
// EXPECT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
// EXPECT-NOT: FAILED CHECK: non-termination
extern int __VERIFIER_nondet_int(void);
extern int service(void);
int main(void) {
  while (1) {
    int call = __VERIFIER_nondet_int();
    if (call < 0 || service())
      return 0;
  }
}
