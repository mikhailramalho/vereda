// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_MEMTRACK$
// A typed pointer store followed by a partial overwrite loses the edge.
#include <stdlib.h>
void **g;
int main(void) {
  g = malloc(sizeof(*g));
  if (!g)
    return 0;
  *g = malloc(8);
  ((unsigned char *)g)[sizeof(*g) - 1] ^= 0xff;
  return 0;
}
