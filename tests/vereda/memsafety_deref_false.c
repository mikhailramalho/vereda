// RUN: --property-file %S/properties/valid-memsafety.prp --force-malloc-success=false
// RUN: -m32 --property-file %S/properties/valid-memsafety.prp --force-malloc-success=false
// EXPECT: ^FALSE_DEREF$
// valid-memsafety: a null dereference answers FALSE_DEREF.
#include <stdlib.h>
int main(void) {
  int *p = malloc(sizeof(int));
  *p = 1;
  free(p);
  return 0;
}
