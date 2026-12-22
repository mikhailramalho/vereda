// RUN: -m32 --property-file %S/properties/valid-memsafety.prp --unwind 65
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp --unwind 65
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdlib.h>
#ifndef SIZE
#define SIZE 32
#endif
static __attribute__((noinline)) void touch(unsigned *p, unsigned n) {
  volatile unsigned local[8];
  local[0] = n;
  *p = local[0];
}
int main(void) {
  unsigned *p[SIZE];
  for (unsigned i = 0; i < SIZE; ++i) {
    p[i] = malloc(sizeof *p[i]);
    if (p[i]) touch(p[i], i);
  }
  for (unsigned j = 0; j < SIZE; ++j)
    if (p[j]) touch(p[j], j);
  for (unsigned j = 0; j < SIZE; ++j) free(p[j]);
}
