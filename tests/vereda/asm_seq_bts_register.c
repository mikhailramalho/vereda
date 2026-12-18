// RUN: -m64 --property-file %S/properties/unreach-call.prp
// RUN: -m32 --property-file %S/properties/unreach-call.prp
// EXPECT: ^UNKNOWN$
#include <stdlib.h>
void reach_error(void) { abort(); }
int main(void) {
  unsigned int w = 0;
  __asm__ volatile ("btsl %1,(%0)" : : "r" (&w), "r" (3));
  if (w == 8) reach_error();
  return 0;
}
