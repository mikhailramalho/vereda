// RUN: --property-file %S/properties/valid-memcleanup.prp
// EXPECT: ^FALSE_MEMCLEANUP$
// valid-memcleanup: an object still reachable from a global at the end is
// not cleaned up, unlike under valid-memtrack (#31).
#include <stdlib.h>
int *g;
int main(void) {
  g = malloc(sizeof *g);
  return 0;
}
