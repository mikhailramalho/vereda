// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The asm receives neither the global nor the volatile local address.
#include <stdint.h>
#include <stdlib.h>
void reach_error(void) { abort(); }
int kept = 7;
int main(void) {
  volatile int local = 2;
  int x;
  __asm__ volatile("movl $1, (%0)" : : "r"((uintptr_t)&x) : "memory");
  if (kept != 7 || local != 2)
    reach_error();
}
