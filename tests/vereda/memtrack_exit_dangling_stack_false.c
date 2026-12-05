// RUN: --property-file %S/properties/valid-memsafety.prp --force-malloc-success
// RUN: --property-file %S/properties/valid-memsafety.prp --force-malloc-success -m32
// EXPECT: ^FALSE_MEMTRACK$
// A dangling pointer into a returned frame cannot root its old contents.
#include <stdlib.h>
int **volatile g;
__attribute__((noinline)) void f(void) {
  int *volatile p = malloc(4);
  g = (int **)&p;
}
int main(void) {
  f();
  exit(0);
}
