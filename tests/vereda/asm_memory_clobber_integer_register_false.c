// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^FALSE_REACH$
// The address reaches the memory clobber as an integer (#1455).
#include <stdint.h>
#include <stdlib.h>
void reach_error(void) { abort(); }

int g;

int main(void) {
  uintptr_t a = (uintptr_t)&g;
  __asm__ __volatile__("movl $1, (%0)" : : "r"(a) : "memory");
  if (g == 1)
    reach_error();
  return 0;
}
