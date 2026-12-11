// RUN: -m64 --property-file %S/../properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN: unsupported: inline asm that may call or jump into the program
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// ops.c supplies storage for native execution only.
#include <stdlib.h>
void reach_error(void) { abort(); }
extern void (*ops)(void);
int main(void) {
  __asm__ volatile("mov %0, ops" :: "r"(reach_error));
  __asm__ volatile("call *%c0" :: "i"(&ops));
  return 0;
}
