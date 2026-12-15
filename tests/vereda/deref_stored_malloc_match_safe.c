// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^TRUE$
// A constant address stored before a malloc is dereferenced only where it
// equals the block's address, so it then points to the block.
#include <stdlib.h>
int main(void) {
  int **pp = malloc(sizeof *pp);
  if (!pp) return 0;
  *pp = (int *)0x10000;
  int *h = malloc(sizeof *h);
  if (!h) { free(pp); return 0; }
  if (*pp == h)
    **pp = 1;
  free(h);
  free(pp);
  return 0;
}
