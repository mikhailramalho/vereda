// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The waiting calls hold their blocks, though the recursive call comes last.
#include <stdlib.h>
static void down(int n) {
  char *p = malloc(4);
  if (n == 0)
    exit(0);
  down(n - 1);
}
int main(void) {
  down(2);
  return 0;
}
