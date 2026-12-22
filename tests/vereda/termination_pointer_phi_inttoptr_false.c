// RUN: -m32 --unwind 3 --termination --prune-const-writes
// RUN: -m64 --unwind 3 --termination --prune-const-writes
// The inttoptr root's object is symbolic, so start + 17 stays reachable.
// EXPECT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
#include <stdint.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
__attribute__((noinline)) static int walk(uintptr_t base, unsigned n) {
  int scan[4] = {1, 2, 0, 3};
  char *start = (char *)base;
  char *p = start;
  for (unsigned i = 0; i < n; ++i) {
    unsigned j = 0;
    while (scan[j & 3]) ++j;
    if (p == start + 17) for (;;) {}
    if (*p) break;
    ++p;
  }
  return 0;
}
int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  __VERIFIER_assume(n <= 1000);
  char a[1000] = {0};
  return walk((uintptr_t)a, n);
}
