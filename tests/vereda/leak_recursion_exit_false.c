// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: forgotten memory
// Every caller has overwritten its only pointer when the innermost call exits.
#include <stdlib.h>

static int returned;

static void down(int n) {
  char *p = malloc(4);
  if (n == 0)
    exit(0);
  p = NULL;
  down(n - 1);
  ++returned; // so that this is not a tail call
}

int main(void) {
  down(2);
  return 0;
}
