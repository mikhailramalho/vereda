// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION FAILED$
// expect FAILED (valid-memtrack): the copy of zeros clears the only pointer
#include <stdlib.h>
#include <string.h>
struct big { void *p; char pad[4096]; };
struct big *g;
static char zeros[2048];
int main(void) {
  g = malloc(sizeof *g);
  if (!g) return 0;
  g->p = malloc(8);
  memcpy(g, zeros, 1500);
  return 0;
}
