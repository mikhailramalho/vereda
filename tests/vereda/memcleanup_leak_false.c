// RUN: --property-file %S/properties/valid-memcleanup.prp
// EXPECT: ^FALSE_MEMCLEANUP$
// EXPECT: dereference failure: forgotten memory
// valid-memcleanup: an object main allocates and never frees (#31).
#include <stdlib.h>
int main(void) {
  int *p = malloc(sizeof *p);
  return p != 0;
}
