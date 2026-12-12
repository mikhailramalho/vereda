// RUN: -m32 --unwind 4 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --unwind 4 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Returned slots at different recursion depths have different layouts (#1677).
#include <stdint.h>
#include <stdlib.h>
void reach_error(void) { exit(42); }
uintptr_t deep;
__attribute__((noinline)) uintptr_t address(int depth) {
  volatile int local = 0;
  if (depth) deep = address(0);
  return (uintptr_t)&local;
}
int main(void) {
  address(1);
  uintptr_t shallow = address(0);
  if (deep == shallow) reach_error();
  return 0;
}
