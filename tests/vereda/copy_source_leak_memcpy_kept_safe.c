// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// expect SUCCESSFUL: only b keeps the pointer, b reachable from a global
#include <stdlib.h>
#include <string.h>
struct big { void *p; char pad[4096]; };
struct big *a, *b;
int main(void) {
  a = malloc(sizeof *a); b = malloc(sizeof *b);
  if (!a || !b) return 0;
  a->p = malloc(8);
  memcpy(b, a, 1500);
  a->p = 0;
  return 0;
}
