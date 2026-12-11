// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN: unsupported: inline asm that may call or jump into the program
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// A comment colon must not move a numeric target back into inline code.
#include <stdlib.h>
void reach_error(void) { abort(); }
int main(void) {
  __asm__ volatile("jmp 2f\n.pushsection .altinstructions,\"ax\" # note: .text\n2: .byte 0xff,0xd0\n.popsection" : : "a"(reach_error));
  reach_error();
}
