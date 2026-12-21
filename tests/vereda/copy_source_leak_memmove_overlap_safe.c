// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// expect SUCCESSFUL: overlapping memmove moves the pointer from offset 0 to 8
#include <stdlib.h>
#include <string.h>
struct big { void *p[256]; };
struct big *a;
int main(void) {
  a = malloc(sizeof *a);
  if (!a) return 0;
  memset(a, 0, sizeof *a);
  a->p[0] = malloc(8);
  memmove(&a->p[1], &a->p[0], 1600);
  a->p[0] = 0;
  return 0;
}
