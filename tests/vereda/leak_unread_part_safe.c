// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Each part of s holds its own block.
#include <stdlib.h>
struct S { char *x; int n; char *y; };
int main(void) {
  struct S s = {0};
  s.x = malloc(4);
  s.y = malloc(4);
  s.n = 1;
  exit(0);
}
