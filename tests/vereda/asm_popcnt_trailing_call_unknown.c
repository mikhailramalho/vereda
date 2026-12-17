// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN: unsupported: inline asm that may call or jump into the program
// A complete register POPCNT cannot hide a trailing indirect call.
#include <stdlib.h>
void reach_error(void) { abort(); }
int main(void) {
  __asm__ volatile(".byte 0xf3,0x0f,0xb8,0xc0,0xff,0xd0" : : : "eax");
  reach_error();
}
