// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_MEMTRACK$
// A callee can lose a caller's allocation without allocating anything itself.
#include <stdlib.h>
static void *root;
__attribute__((noinline)) static void finish(void) { root = 0; }
int main(void) {
  root = malloc(8);
  finish();
  abort();
}
