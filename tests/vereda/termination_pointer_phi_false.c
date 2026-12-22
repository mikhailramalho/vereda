// RUN: -m32 --unwind 3 --termination --prune-const-writes
// RUN: -m64 --unwind 3 --termination --prune-const-writes
// EXPECT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// The infinite branch first becomes reachable after the unwind bound.
// Fixing the pointer to its entry offset would miss it.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);

int main(void) {
  char a[1000] = {0};
  int scan[4] = {1, 2, 0, 3};
  unsigned n = __VERIFIER_nondet_uint();
  __VERIFIER_assume(n <= 1000);
  char *p = a;
  for (unsigned i = 0; i < n; ++i, ++p) {
    unsigned j = 0;
    while (scan[j & 3])
      ++j;
    if (*p)
      return j;
    if (p == a + 17)
      for (;;) {}
  }
  return 0;
}
