// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_MEMTRACK$
// A top byte of a pointer rewritten with another value.
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
char **g;
int main(void) {
  g = malloc(sizeof *g);
  if (!g)
    return 0;
  char *p = malloc(8);
  if (!p || (uint64_t)(uintptr_t)p >> 48) {
    free(p);
    free(g);
    return 0;
  }
  *g = p;
  p = 0;
  memset((char *)g + sizeof *g - 1, 0xff, 1);
  return 0;
}
