// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^TRUE$
// valid-memtrack (#32): a global still points to the object at main's return.
#include <stdlib.h>
int *g;
int main(void) {
  g = malloc(sizeof *g);
  return 0;
}
