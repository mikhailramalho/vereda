// RUN: -m32 --unwind 4 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --unwind 4 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// One local in successive calls can occupy the same stack slot (#1677).
#include <stdint.h>
#include <stdlib.h>
void reach_error(void) { exit(42); }
__attribute__((noinline)) uintptr_t address(void) {
  volatile int local = 0;
  return (uintptr_t)&local;
}
int main(void) {
  uintptr_t first = address();
  uintptr_t second = address();
  uintptr_t third = address();
  if (first == second && second == third) reach_error();
  return 0;
}
