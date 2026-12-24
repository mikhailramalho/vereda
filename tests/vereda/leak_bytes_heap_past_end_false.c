// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_MEMTRACK$
// As LeakSanitizer, a pointer past the end is not into the block.
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
void **g;
int main(void) {
  g = malloc(sizeof *g);
  if (!g)
    return 0;
  char *p = malloc(8);
  *g = p ? p + 8 : 0;
  return 0;
}
