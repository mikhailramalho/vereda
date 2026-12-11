// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN: unsupported: inline asm that may write memory at
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// An inline asm with a "memory" clobber may write through an address it is
// given as an integer, here as a constant: nothing says which object that
// is, so the asm is refused (#1444).
#include <stdint.h>
#include <stdlib.h>
void reach_error(void) { abort(); }

int g;

int main(void) {
  __asm__ __volatile__("movl $1, %P0" : : "i"((unsigned long)&g) : "memory");
  if (g == 1)
    reach_error();
  return 0;
}
