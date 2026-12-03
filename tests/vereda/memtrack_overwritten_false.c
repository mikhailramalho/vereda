// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_MEMTRACK$
// valid-memtrack (#32): the global no longer points to the object.
#include <stdlib.h>
int *g;
int main(void) {
  g = malloc(sizeof *g);
  g = 0;
  return 0;
}
