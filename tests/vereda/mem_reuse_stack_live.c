// RUN: -m32 --unwind 4 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --unwind 4 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Recursive instances of the same local must remain disjoint (#1677).
#include <stdint.h>
#include <stdlib.h>
void reach_error(void) { exit(42); }
__attribute__((noinline)) uintptr_t address(int depth) {
  volatile int local = 0;
  uintptr_t here = (uintptr_t)&local;
  if (depth) {
    uintptr_t below = address(0);
    if (here == below) reach_error();
  }
  return here;
}
int main(void) { address(1); address(1); return 0; }
