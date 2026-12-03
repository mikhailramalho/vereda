// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^TRUE$
// valid-memtrack (#32): a global still points to the object at exit.
#include <stdlib.h>
int *g;
int main(void) {
  g = malloc(sizeof *g);
  exit(0);
}
