// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// An integer may retain a stack address across a store and a reload.
#include <stdint.h>
#include <stdlib.h>
void reach_error(void) { abort(); }
int main(void) {
  int x = 0;
  volatile uintptr_t address = (uintptr_t)&x;
  __asm__ volatile("movl $1, (%0)" : : "r"(address) : "memory");
  if (x == 1)
    reach_error();
}
