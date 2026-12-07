// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_MEMTRACK$
// Losing the allocation at f's normal return already violates memtrack.
// A later abnormal termination cannot undo that earlier violation (#853).
#include <assert.h>
#include <stdlib.h>
void f(void) {
  int *p = malloc(sizeof(int));
  if (p)
    *p = 1;
}
int main(void) {
  f();
  assert(0);
}
