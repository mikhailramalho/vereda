// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_MEMTRACK$
// A second loop replaces both kinds of words.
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
  for (unsigned i = 0; i < 32; i++) {
    g[2 * i] = i;
    g[2 * i + 1] = 5;
  }
  return 0;
}
