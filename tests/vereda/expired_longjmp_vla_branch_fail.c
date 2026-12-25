// RUN: --unwind 4
// EXPECT: accessed expired variable pointer
// EXPECT: ^VERIFICATION FAILED$
// The setjmp runs on one branch only; the jump ends l all the same (C17
// 6.2.4p7). AddressSanitizer is
// silent: it unpoisons the stack on longjmp.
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
    return *keep - 1;
  if (c) {
    int l[n];
    l[0] = 1;
    keep = l;
    longjmp(env, 1);
  }
  return 0;
}
