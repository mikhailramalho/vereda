// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The first byte can name a different allocation. Replacing the low byte
// of b + 512 by any byte leaves the address in b.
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
  return 0;
}
