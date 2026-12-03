// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_MEMTRACK$
// valid-memtrack (#32): main's locals end with its return, so an object
// only they point to is lost there, as ESBMC and CPAchecker count it.
#include <stdlib.h>
int main(void) {
  int *p = malloc(sizeof *p);
  if (p)
    *p = 1;
  return 0;
}
