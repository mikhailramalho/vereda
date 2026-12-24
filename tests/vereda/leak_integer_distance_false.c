// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_MEMTRACK$
// The distance alone is no reference.
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
uintptr_t g, d;
int main(void) {
  char *p = malloc(8), *q = malloc(8);
  if (!p || !q) {
    free(p);
    free(q);
    return 0;
  }
  d = p - q;
  free(q);
  p = 0;
  return 0;
}
