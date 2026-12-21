// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Arithmetic on an address integer compared with a first-page constant can
// wrap past 0 only if the object lies in the last page (#2302).
#include <stdint.h>
char g[4];
void reach_error(void) { __builtin_abort(); }
int main(void) {
  if ((uintptr_t)(g + 3) + 1 == 0)
    reach_error();
  return 0;
}
