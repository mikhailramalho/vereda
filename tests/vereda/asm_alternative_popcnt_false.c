// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// Replacement bytes encode a register POPCNT and no transfer.
#include <stdlib.h>
void reach_error(void) { abort(); }
int main(void) {
  unsigned result;
  __asm__ volatile("call external_count\n.pushsection .altinstr_replacement,\"ax\"\n"
                   ".byte 0xf3,0x40,0x0f,0xb8,0xc7\n.popsection"
                   : "=a"(result) : "D"(0));
  if (!result)
    reach_error();
}
