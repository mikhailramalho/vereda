// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^TRUE$
// valid-memtrack (#32): the object is freed.
#include <stdlib.h>
int main(void) {
  int *p = malloc(sizeof *p);
  free(p);
  return 0;
}
