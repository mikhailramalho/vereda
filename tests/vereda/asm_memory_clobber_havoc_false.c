// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^FALSE_REACH$
// An inline asm with a "memory" clobber may write the global its text names,
// here the one the error depends on. Without memory-safety checks the walker makes what
// such an asm may write unknown (#1370).
#include <stdlib.h>
void reach_error(void) { abort(); }

static int g;

int main(void) {
  __asm__ __volatile__("movl $1, g(%%rip)" : : : "memory");
  if (g == 1)
    reach_error();
  return 0;
}
