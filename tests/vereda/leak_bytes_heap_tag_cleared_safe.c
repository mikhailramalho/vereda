// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The top half-word of a pointer holds a tag for a while, then zero again.
#include <stdint.h>
#include <stdlib.h>
union word {
  void *p;
  uint16_t tag[sizeof(void *) / 2];
} *h;
int main(void) {
  h = malloc(sizeof *h);
  if (!h)
    return 0;
  h->p = malloc(4);
  if (sizeof(void *) == 8) {
    h->tag[3] = 7;
    h->tag[3] = 0;
  }
  return 0;
}
