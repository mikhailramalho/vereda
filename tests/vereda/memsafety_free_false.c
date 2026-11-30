// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_FREE$
// valid-memsafety: a double free answers FALSE_FREE.
#include <stdlib.h>
int main(void) {
  int *p = malloc(sizeof(int));
  free(p);
  free(p);
  return 0;
}
