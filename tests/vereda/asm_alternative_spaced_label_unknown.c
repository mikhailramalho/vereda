// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN: unsupported: inline asm that may call or jump into the program
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// Whitespace before a label colon must not hide executable bytes.
#include <stdlib.h>
void reach_error(void) { abort(); }
int main(void) {
  __asm__ volatile("1 : .byte 0xff,0xd0" : : "a"(reach_error));
  reach_error();
}
