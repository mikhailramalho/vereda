// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Each suspended call still holds its own block in p, though none uses it again.
#include <stdlib.h>

static int returned;

static void down(int n) {
  char *p = malloc(4);
  if (n == 0)
    exit(0);
  down(n - 1);
  ++returned; // so that this is not a tail call
}

int main(void) {
  down(2);
  return 0;
}
