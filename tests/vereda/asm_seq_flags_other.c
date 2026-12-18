// RUN: -m64 --property-file %S/properties/unreach-call.prp
// RUN: -m32 --property-file %S/properties/unreach-call.prp
// EXPECT: ^FALSE_REACH$
#include <stdlib.h>
void reach_error(void) { abort(); }
int main(void) {
  unsigned long flags;
  __asm__ volatile ("pushf ; pop %0" : "=r" (flags));
  if (flags & 1) reach_error();
  return 0;
}
