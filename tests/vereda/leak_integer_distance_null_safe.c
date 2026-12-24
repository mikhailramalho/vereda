// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The distance from a null pointer is the address.
#include <stdint.h>
#include <stdlib.h>
uintptr_t g;
volatile uintptr_t d;
char *base;
int main(void) {
  int x = 0;
  char *p = malloc(8);
  if (!p)
    return 0;
  g = (uintptr_t)p - (uintptr_t)base;
  p = 0;
  return 0;
}
