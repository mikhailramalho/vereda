// The loop's exit depends on a nondet value, so an assumption follows it. An
// assumption step belongs to no invocation and must not end the bindings that
// let the counterexample write a heap pointer as the local holding it (#1367).
// RUN: --max-k-step 5 --force-malloc-success
// RUN: -m32 --max-k-step 5 --force-malloc-success
// EXPECT: \[PROGRESS\] Resuming main
// EXPECT: (?s)  __VERIFIER_assume\(n >= 3\);\n.*  copy = holder;.*  __VERIFIER_assume\(n >= 3\);\n.*  copy = holder;
// EXPECT: ^VERIFICATION FAILED$
#include <stdlib.h>
extern void __VERIFIER_assert(int);
extern void __VERIFIER_assume(int);
extern unsigned __VERIFIER_nondet_uint(void);
int *sink;
__attribute__((noinline)) static void copy_after_loop(int *arg, int step) {
  int *holder = arg;
  int i = 0;
  unsigned n = __VERIFIER_nondet_uint();
  while (i < 3 && i < n)
    i += step;
  __VERIFIER_assume(n >= 3);
  int *copy = holder;
  sink = copy;
}
int main(void) {
  int *p = malloc(sizeof *p);
  copy_after_loop(p, 1);
  copy_after_loop(p, 1);
  __VERIFIER_assert(sink != p);
}
