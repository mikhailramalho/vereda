// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN: unsupported: inline asm that may call or jump into the program
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// Replacement code must be checked even though emitted in another section.
#include <stdlib.h>
void reach_error(void) { abort(); }
int main(void) {
  __asm__ volatile("661: nop\n.pushsection .altinstr_replacement,\"ax\"\n6641: push %0; ret\n6651:\n.popsection" : : "r" (reach_error));
  reach_error();
}
