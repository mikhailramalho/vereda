// A saved callee frame keeps its invocation token across incremental resumes.
// A later invocation of the same callee gets a different token.
// RUN: --max-k-step 5 --force-malloc-success
// RUN: -m32 --max-k-step 5 --force-malloc-success
// EXPECT: \[PROGRESS\] Resuming main
// EXPECT: (?s)  copy = holder;.*  copy = holder;
// EXPECT: ^VERIFICATION FAILED$
#include <stdlib.h>
extern void __VERIFIER_assert(int);
extern unsigned __VERIFIER_nondet_uint(void);
int *sink;
__attribute__((noinline)) static void copy_after_loop(int *arg, int step) {
  int *holder = arg;
  int i = 0;
  // u * u != 2 always holds, but the walker cannot fold it: the loop's
  // iterations keep an open check, so the loop stays cut at the bound (#1325).
  unsigned u = __VERIFIER_nondet_uint();
  while (i < 3) {
    __VERIFIER_assert(u * u != 2);
    i += step;
  }
  int *copy = holder;
  sink = copy;
}
int main(void) {
  int *p = malloc(sizeof *p);
  copy_after_loop(p, 1);
  copy_after_loop(p, 1);
  __VERIFIER_assert(sink != p);
}
