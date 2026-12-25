// RUN: --unwind 5
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Each jump ends l, and each way back into its block makes a new one.
#include <setjmp.h>
#include <stdlib.h>
static jmp_buf env;
int *keep;
int main(void) {
  volatile int i = 0;
  setjmp(env);
  {
    int l = i;
    keep = &l;
    i = i + 1;
    if (*keep != l)
      abort();
    if (i < 3)
      longjmp(env, 1);
    return *keep - 2;
  }
}
