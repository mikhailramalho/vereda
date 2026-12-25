// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The program ends in a function the last call calls: the waiting calls hold
// their blocks.
#include <stdlib.h>
static void stop(int n) {
  if (n == 0)
    exit(0);
}
static void down(int n) {
  char *p = malloc(4);
  stop(n);
  down(n - 1);
}
int main(void) {
  down(2);
  return 0;
}
