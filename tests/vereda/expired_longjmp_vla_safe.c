// RUN: --unwind 4
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The jump ends l, not the array a declared before the setjmp.
#include <setjmp.h>
static jmp_buf env;
int *keep;
int main(void) {
  volatile int n = 2;
  int a[n];
  a[0] = 1;
  keep = a;
  if (setjmp(env))
    return *keep - 1;
  {
    int l[n];
    l[0] = 1;
    longjmp(env, l[0]);
  }
}
