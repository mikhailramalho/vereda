// RUN: -m32 --unwind 3 --termination --prune-const-writes
// RUN: -m64 --unwind 3 --termination --prune-const-writes
// Both objects of the pre-loop choice stay in the pre-state, so b + 17 does.
// EXPECT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  __VERIFIER_assume(n <= 1000);
  char a[1000] = {0}, b[1000] = {0};
  int scan[4] = {1, 2, 0, 3};
  char *p = __VERIFIER_nondet_uint() ? a : b;
  for (unsigned i = 0; i < n; ++i) {
    unsigned j = 0;
    while (scan[j & 3]) ++j;
    if (p == b + 17) for (;;) {}
    if (*p) break;
    ++p;
  }
  return 0;
}
