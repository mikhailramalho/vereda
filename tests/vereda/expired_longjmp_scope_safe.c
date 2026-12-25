// RUN: --unwind 4
// EXPECT: ^VERIFICATION SUCCESSFUL$
// l's block holds the setjmp too, so l lives on after the jump, though its
// declaration comes after the setjmp (C17 6.2.4p6).
#include <setjmp.h>
static jmp_buf env;
int *keep;
int main(void) {
  if (setjmp(env))
    return *keep - 1;
  volatile int l = 1;
  keep = (int *)&l;
  longjmp(env, 1);
}
