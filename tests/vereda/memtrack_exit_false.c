// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_MEMTRACK$
// valid-memtrack (#32): at exit, f's frame is gone and nothing else points
// to the object it allocated.
#include <stdlib.h>
void f(void) {
  int *p = malloc(sizeof *p);
  if (p)
    *p = 1;
}
int main(void) {
  int *q = malloc(sizeof *q);
  f();
  if (q)
    *q = 2;
  exit(0);
}
