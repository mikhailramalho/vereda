// RUN: --unwind 4
// EXPECT: ^VERIFICATION SUCCESSFUL$
// As expired_longjmp_vla_branch_fail.c, without the read of l.
#include <setjmp.h>
extern int __VERIFIER_nondet_int(void);
static jmp_buf env;
int *keep;
int main(void) {
  volatile int n = 2;
  int c = __VERIFIER_nondet_int(), r = 0;
  if (c)
    r = setjmp(env);
  if (r)
    return r - 1;
  if (c) {
    int l[n];
    l[0] = 1;
    keep = l;
    longjmp(env, 1);
  }
  return 0;
}
