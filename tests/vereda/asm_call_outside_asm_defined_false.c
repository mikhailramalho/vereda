// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN: unsupported: inline asm that may call or jump into the program
// EXPECT-NOT: VERIFICATION SUCCESSFUL
#include <stdlib.h>
void reach_error(void) { abort(); }
extern void (*ops)(void);
__asm__(".data\n.globl ops\nops: .quad reach_error\n.text");
int main(void) {
  __asm__ volatile("call *%c0" :: "i"(&ops));
  return 0;
}
