// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: forgotten memory
// The innermost call loses its block on return, while two calls of the same
// function are active.
#include <stdlib.h>

static void walk(int n) {
  if (n == 0) {
    char *p = malloc(4);
    if (p)
      p[0] = 1;
    return;
  }
  walk(n - 1);
  if (n == 1)
    exit(0);
}

int main(void) {
  walk(2);
  return 0;
}
