// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_MEMTRACK$
// valid-memtrack (#32): the only pointer to the object is a local of f,
// gone when f returns, as in Juliet's CWE401 tasks.
#include <stdlib.h>
void f(void) {
  int *p = malloc(sizeof *p);
  if (p)
    *p = 1;
}
int main(void) {
  f();
  return 0;
}
