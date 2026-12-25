// RUN: --unwind 4
// EXPECT: ^VERIFICATION SUCCESSFUL$
// As expired_longjmp_scope_safe.c, with l declared in lines of another file,
// as an #include in the block gives.
#include <setjmp.h>
static jmp_buf env;
int *keep;
int main(void) {
  if (setjmp(env))
    return *keep - 1;
#line 1 "other.h"
  volatile int l = 1;
#line 13 "expired_longjmp_line_safe.c"
  keep = (int *)&l;
  longjmp(env, 1);
}
