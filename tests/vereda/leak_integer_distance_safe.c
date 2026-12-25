// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A pointer rebuilt from another one and the distance between them.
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
  d = (uintptr_t)p - (uintptr_t)q;
  g = (uintptr_t)q + d;
  free(q);
  p = 0;
  return 0;
}
