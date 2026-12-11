// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN: unsupported: inline asm that may call or jump into the program
// EXPECT-NOT: VERIFICATION SUCCESSFUL
#include <stdlib.h>
void reach_error(void) { abort(); }
int main(void) {
  __asm__ volatile("jmp 1f; .skip 1,0xc3; 1:");
  reach_error();
}
