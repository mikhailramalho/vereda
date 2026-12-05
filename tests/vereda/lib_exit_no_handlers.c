// A raw declaration leaves the call's continuation in the input IR.
// RUN: --unwind 3
// RUN: -m32 --unwind 3
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
#include <stdlib.h>
extern void end_now(int) __asm__("_exit");
static void handler(void) { assert(0); }
int main(void) {
  atexit(handler);
  end_now(0);
  assert(0);
}
