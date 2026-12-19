// RUN: -m64 --property-file %S/properties/unreach-call.prp
// RUN: -m32 --property-file %S/properties/unreach-call.prp
// EXPECT: ^TRUE$
#include <stdlib.h>
void reach_error(void) { abort(); }
int main(void) {
  unsigned long saved, reg;
  __asm__ volatile ("pushf ; pop %0" : "=rm" (saved) : : "memory");
  __asm__ volatile ("pushf ; pop %0" : "=r" (reg));
  if (!(saved & 2) || !(reg & 2)) reach_error();
  return 0;
}
