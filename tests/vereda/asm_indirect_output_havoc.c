// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: ^TRUE$
// An inline asm without a "memory" clobber writes its memory outputs and
// nothing else: another object keeps its value (#1370).
#include <stdlib.h>
void reach_error(void) { abort(); }

static int g = 7;

int main(void) {
  int x = 0, y = 7;
  __asm__ __volatile__("movl $1, %0" : "=m"(x));
  if (y != 7 || g != 7)
    reach_error();
  return 0;
}
