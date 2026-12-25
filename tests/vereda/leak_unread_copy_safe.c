// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// t still holds the block at exit, though the program never reads it.
#include <stdlib.h>
struct S { char *x; long n; };
int main(void) {
  struct S s, t;
  s.n = 1;
  s.x = malloc(4);
  t = s;
  s.x = NULL;
  exit(0);
}
