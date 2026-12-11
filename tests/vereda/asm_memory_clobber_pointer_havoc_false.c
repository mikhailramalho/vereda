// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^FALSE_REACH$
// An inline asm with a "memory" clobber may write through a pointer it is
// given in a register, here to the value the error depends on (#1370).
#include <stdlib.h>
void reach_error(void) { abort(); }

int main(void) {
  int x = 0;
  int *p = &x;
  __asm__ __volatile__("movl $1, (%0)" : : "r"(p) : "memory");
  if (x == 1)
    reach_error();
  return 0;
}
