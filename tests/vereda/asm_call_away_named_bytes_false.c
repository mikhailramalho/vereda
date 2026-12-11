// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN: unsupported: inline asm that may call or jump into the program
// EXPECT-NOT: VERIFICATION SUCCESSFUL
#include <stdlib.h>
void reach_error(void) { abort(); }
int main(void) {
  __asm__ volatile("jmp away_code\n3:\n.pushsection .foo,\"ax\"\naway_code: .byte 0xff, 0xd0\n jmp 3b\n.popsection" :: "a"(reach_error));
  return 0;
}
