// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: forgotten memory
// even's parameter is its only pointer to the block odd passed, and odd keeps
// none. An invocation that has not reached its malloc yet holds no block.
#include <stdlib.h>

static void odd(int n, char *p);

static void even(int n, char *p) {
  if (n == 0)
    exit(0);
  p = NULL;
  odd(n - 1, malloc(4));
  free(p);
}

static void odd(int n, char *p) {
  even(n - 1, malloc(4));
  free(p);
}

int main(void) {
  even(4, malloc(4));
  return 0;
}
