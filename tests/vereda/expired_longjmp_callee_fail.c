// RUN: --unwind 4
// EXPECT: accessed expired variable pointer `l'
// EXPECT: ^VERIFICATION FAILED$
// The jump leaves a callee's frame and the block that called it (C17
// 6.2.4p6). AddressSanitizer is
// silent: it unpoisons the stack on longjmp.
#include <setjmp.h>
static jmp_buf env;
int *keep;
static void jump(int *p) { longjmp(env, *p); }
int main(void) {
  if (setjmp(env))
    return *keep - 1;
  {
    int l = 1;
    keep = &l;
    jump(keep);
  }
  return 0;
}
