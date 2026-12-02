// RUN: --property-file %S/properties/valid-memcleanup.prp
// EXPECT: ^FALSE_MEMCLEANUP$
// valid-memcleanup: exit ends the program with the object not freed (#31).
#include <stdlib.h>
int main(void) {
  int *p = malloc(sizeof *p);
  if (p)
    *p = 1;
  exit(0);
}
