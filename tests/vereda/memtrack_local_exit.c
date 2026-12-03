// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^TRUE$
// valid-memtrack (#32): at exit the frames are still on the call stack,
// and their locals keep what they point to tracked.
#include <stdlib.h>
void f(int *p) {
  if (p)
    *p = 1;
  exit(0);
}
int main(void) {
  int *p = malloc(sizeof *p);
  f(p);
  return 0;
}
