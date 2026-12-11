// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN: unsupported: inline asm that may call or jump into the program
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// A colon in a comment cannot turn the actual RET fill into a NOP fill.
#include <stdlib.h>
void reach_error(void) { abort(); }
int main(void) {
  __asm__ volatile("jmp 1f\n.skip 1,0xc3 # note: .skip 1,0x90\n1:");
  reach_error();
}
