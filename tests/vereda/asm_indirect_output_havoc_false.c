// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^FALSE_REACH$
// An inline asm writes its memory outputs: the object one points into is
// unknown after it, here the value the error depends on (#1370).
#include <stdlib.h>
void reach_error(void) { abort(); }

int main(void) {
  int x = 0;
  __asm__ __volatile__("movl $1, %0" : "=m"(x));
  if (x == 1)
    reach_error();
  return 0;
}
