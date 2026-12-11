// RUN: -m64 --property-file %S/../properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN: unsupported: inline asm that may call or jump into the program
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// ops.c supplies storage only for native execution; verification must
// retain the external declaration to exercise the outside-call exemption.
#include <stdlib.h>
void reach_error(void) { abort(); }
extern void (*ops)(void);
int main(void) {
  __asm__ volatile("call *%c0" :: "i"(&ops));
  __asm__ volatile("call %P0" :: "i"(reach_error));
  return 0;
}
