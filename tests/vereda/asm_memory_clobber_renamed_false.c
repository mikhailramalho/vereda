// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^FALSE_REACH$
// The asm writes a global by the symbol name its declaration gives it,
// which is not its name in the IR (#1444).
#include <stdlib.h>
void reach_error(void) { abort(); }

int g __asm__("\001gsym");

int main(void) {
  __asm__ __volatile__("movl $1, gsym(%%rip)" : : : "memory");
  if (g == 1)
    reach_error();
  return 0;
}
