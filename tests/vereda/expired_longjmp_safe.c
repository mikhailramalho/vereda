// RUN: --unwind 4
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A longjmp leaves the block, and nothing reads the local after.
#include <setjmp.h>
static jmp_buf env;
int *keep;
int main(void) {
  int r = 0;
  if (setjmp(env))
    return 0;
  {
    int l = 1;
    keep = &l;
    r = *keep - 1;
    longjmp(env, 1);
  }
}
