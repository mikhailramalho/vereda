// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A block returned through active calls of the same function stays held.
#include <stdlib.h>

static char *walk(int n) {
  if (n == 0)
    return malloc(4);
  char *mine = malloc(4);
  char *p = walk(n - 1);
  free(mine);
  if (n == 1)
    exit(0);
  return p;
}

int main(void) {
  free(walk(2));
  return 0;
}
