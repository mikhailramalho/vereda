// A jump back skips the write that follows it.
// RUN: -m32 --incremental-bmc --k-induction --property unreach-call
// RUN: -m64 --incremental-bmc --k-induction --property unreach-call
// EXPECT-NOT: error calls$
// EXPECT: ^VERIFICATION FAILED$
extern void reach_error(void);
#include <setjmp.h>
static int s;
static jmp_buf b;
int main(void) {
  if (setjmp(b)) {
    if (s)
      reach_error();
    return 0;
  }
  s = 1;
  longjmp(b, 1);
}