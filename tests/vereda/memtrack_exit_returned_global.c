// RUN: --property-file %S/properties/valid-memsafety.prp --force-malloc-success
// RUN: --property-file %S/properties/valid-memsafety.prp --force-malloc-success -m32
// EXPECT: ^TRUE$
// A returned frame may leave a heap object reachable through a global.
#include <stdlib.h>
int *volatile g;
__attribute__((noinline)) void f(void) {
  int *volatile p = malloc(4);
  g = p;
}
int main(void) {
  f();
  exit(0);
}
