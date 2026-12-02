// RUN: --property-file %S/properties/valid-memcleanup.prp
// EXPECT: ^TRUE$
// valid-memcleanup: an object freed before main returns (#31).
#include <stdlib.h>
int main(void) {
  int *p = malloc(sizeof *p);
  free(p);
  return 0;
}
