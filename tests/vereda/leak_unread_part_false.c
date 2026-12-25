// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: forgotten memory
// The first block is lost: a later one replaces it in the same part of s.
#include <stdlib.h>
struct S { char *x; int n; char *y; };
int main(void) {
  struct S s = {0};
  s.x = malloc(4);
  s.x = malloc(4);
  s.n = 1;
  exit(0);
}
