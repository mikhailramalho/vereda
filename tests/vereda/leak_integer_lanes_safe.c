// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A summarised loop with two stores keeps the address in every other word.
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
uintptr_t g[64];
int main(void) {
  uintptr_t p = (uintptr_t)malloc(8);
  for (unsigned i = 0; i < 32; i++) {
    g[2 * i] = p;
    g[2 * i + 1] = i;
  }
  return 0;
}
