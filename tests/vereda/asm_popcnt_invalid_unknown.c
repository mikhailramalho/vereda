// RUN: -m64 -DCASE=0 --property-file %S/properties/unreach-call.prp
// RUN: -m64 -DCASE=1 --property-file %S/properties/unreach-call.prp
// RUN: -m32 -DCASE=2 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN: unsupported: inline asm that may call or jump into the program
// Reject a truncated instruction, a memory operand and REX in 32-bit mode.
#include <stdlib.h>
void reach_error(void) { abort(); }
int main(void) {
#if CASE == 0
  __asm__ volatile(".byte 0xf3,0x0f,0xb8");
#elif CASE == 1
  __asm__ volatile(".byte 0xf3,0x0f,0xb8,0x00");
#else
  __asm__ volatile(".byte 0xf3,0x40,0x0f,0xb8,0xc7");
#endif
  reach_error();
}
