// RUN: -m64 --property-file %S/properties/unreach-call.prp
// RUN: -m32 --property-file %S/properties/unreach-call.prp
// EXPECT: ^FALSE_REACH$
#include <stdlib.h>
void reach_error(void) { abort(); }
int main(void) {
  unsigned long x = 17, y;
  __asm__ volatile ("push %1 ; pop %0" : "=r" (y) : "r" (x));
  if (y == 17) reach_error();
  return 0;
}
