// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_MEMTRACK$
// A byte of a in the second word does not keep a alive when its own
// slot is erased. The second word still addresses b.
#include <stdlib.h>
#include <string.h>
char **roots;
int main(void) {
  roots = malloc(2 * sizeof *roots);
  char *a = malloc(1024), *b = malloc(1024);
  if (!roots || !a || !b)
    abort();
  roots[0] = a;
  roots[1] = b + 512;
  memcpy(&roots[1], &roots[0], 1);
  roots[0] = 0;
  return 0;
}
