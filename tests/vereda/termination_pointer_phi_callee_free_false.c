// RUN: -m32 --unwind 3 --termination --prune-const-writes
// RUN: -m64 --unwind 3 --termination --prune-const-writes
// A callee frees the argument's object inside the loop: refused, never TRUE.
// EXPECT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
#include <stdlib.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
// The callee frees the argument's object; the walk then never reads it again
// and spins once p reaches a + 17.
__attribute__((noinline)) static void release(char *x) { free(x); }
__attribute__((noinline)) static int walk(char *a, unsigned n) {
  int scan[4] = {1, 2, 0, 3};
  char *p = a;
  for (unsigned i = 0; i < n; ++i) {
    unsigned j = 0;
    while (scan[j & 3]) ++j;
    if (i == 1) release(a);
    if (p == a + 17) for (;;) {}
    if (i == 0 && *p) break;
    ++p;
  }
  return 0;
}
int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  __VERIFIER_assume(n <= 1000);
  char *a = calloc(1000, 1);
  if (!a) return 0;
  return walk(a, n);
}
