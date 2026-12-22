// RUN: -m32 --unwind 3 --termination --prune-const-writes
// RUN: -m64 --unwind 3 --termination --prune-const-writes
// A free in a callee is refused under an argument root even when it frees
// another block (#376); hence UNKNOWN.
// EXPECT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
#include <stdlib.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
static char *spare;
__attribute__((noinline)) static void release(void) {
  free(spare);
  spare = 0;
}
__attribute__((noinline)) static int walk(char *a, unsigned n) {
  int scan[4] = {1, 2, 0, 3};
  char *p = a;
  for (unsigned i = 0; i < n; ++i) {
    unsigned j = 0;
    while (scan[j & 3]) ++j;
    if (i == 1) release();
    if (*p) break;
    ++p;
  }
  return 0;
}
int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  __VERIFIER_assume(n <= 1000);
  char a[1000] = {0};
  spare = malloc(1);
  return walk(a, n);
}
