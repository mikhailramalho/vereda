// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_DEREF$
// EXPECT: invalid-pointer-dereference
// A constant address stored before a malloc is dereferenced whether or not
// it equals the block's address: where it does not, it names no object.
#include <stdlib.h>
int main(void) {
  int **pp = malloc(sizeof *pp);
  if (!pp) return 0;
  *pp = (int *)0x10000;
  int *h = malloc(sizeof *h);
  if (!h) { free(pp); return 0; }
  **pp = 1;
  free(h);
  free(pp);
  return 0;
}
