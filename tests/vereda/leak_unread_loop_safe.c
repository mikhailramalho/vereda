// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The copy made in the loop holds the block.
#include <stdlib.h>
struct S { char *x; long n; char *p; };
struct U { struct S i; char *z; };
int main(void) {
  struct S s = {0}, t = {0};
  struct U u = {{0}};
  s.x = malloc(4);
  u.i = s;
  for (int i = 0; i < 2; ++i)
    s.p = u.i.x;
  s.x = NULL;
  u.i = t;
  exit(0);
}
