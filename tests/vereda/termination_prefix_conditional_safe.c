// RUN: -m32 --max-k-step 4 --termination --prune-const-writes
// RUN: -m64 --max-k-step 4 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
// A write prefix must leave every unreached byte at its entry value.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  __VERIFIER_assume(n > 8 && n < 1000);
  unsigned char a[1024] = {0};
  for (unsigned long i = 0; i < n; ++i) {
    if (a[i]) { for (;;) {} }
    if (__VERIFIER_nondet_uint()) a[i] = 1;
    if (__VERIFIER_nondet_uint()) a[i] = 2;
  }
  return 0;
}
