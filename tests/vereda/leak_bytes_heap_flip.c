// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_MEMTRACK$
#include <stdlib.h>
#include <string.h>
void *g;
int main(void) {
  unsigned char *box = malloc(sizeof(void *));
  if (!box)
    return 0;
  g = box;
  void *p = malloc(8);
  if (!p)
    return 0;
  memcpy(box, &p, sizeof p);
  p = 0;
  box[0] ^= 0xff;
  return 0;
}
