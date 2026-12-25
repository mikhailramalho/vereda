// RUN: --unwind 4
// EXPECT: accessed expired variable pointer
// EXPECT: ^VERIFICATION FAILED$
// The jump goes back to before l's declaration, which ends the array's life
// (C17 6.2.4p7). AddressSanitizer is
// silent: it unpoisons the stack on longjmp.
#include <setjmp.h>
static jmp_buf env;
int *keep;
int main(void) {
  volatile int n = 2;
  if (setjmp(env))
    return *keep - 1;
  {
    int l[n];
    l[0] = 1;
    keep = l;
    longjmp(env, 1);
  }
}
