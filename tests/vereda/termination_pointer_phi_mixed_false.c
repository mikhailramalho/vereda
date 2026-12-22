// RUN: -m32 --unwind 3 --termination --prune-const-writes
// RUN: -m64 --unwind 3 --termination --prune-const-writes
// The argument stays among the mixed roots, so arg + 17 stays reachable.
// EXPECT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
static char g[1000];
__attribute__((noinline)) static int walk(char *arg, unsigned n, unsigned pick) {
  char local[1000] = {0};
  int scan[4] = {1, 2, 0, 3};
  char *p = pick == 0 ? arg : pick == 1 ? local : g;
  for (unsigned i = 0; i < n; ++i) {
    unsigned j = 0;
    while (scan[j & 3]) ++j;
    if (p == arg + 17) for (;;) {}
    if (*p) break;
    ++p;
  }
  return 0;
}
int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  __VERIFIER_assume(n <= 1000);
  char a[1000] = {0};
  return walk(a, n, __VERIFIER_nondet_uint());
}
