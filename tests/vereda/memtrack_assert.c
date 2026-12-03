// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^TRUE$
// valid-memtrack is not checked where a failed assert ends the run, as ESBMC's
// SV-COMP wrapper passes --no-abnormal-memory-leak (#754): the object f
// loses gives no violation.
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
