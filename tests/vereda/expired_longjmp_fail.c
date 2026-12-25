// RUN: --unwind 4
// EXPECT: accessed expired variable pointer `l'
// EXPECT: ^VERIFICATION FAILED$
// The longjmp ends l's block, and with it l's life (C17 6.2.4p6).
// AddressSanitizer is silent: it unpoisons the stack on longjmp.
#include <setjmp.h>
static jmp_buf env;
int *keep;
int main(void) {
  if (setjmp(env))
    return *keep - 1;
  {
    int l = 1;
    keep = &l;
    longjmp(env, 1);
  }
}
