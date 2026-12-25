// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: forgotten memory
// As leak_unread_copy_safe.c, but t is overwritten too.
#include <stdlib.h>
struct S { char *x; long n; };
int main(void) {
  struct S s, t;
  s.n = 1;
  s.x = malloc(4);
  t = s;
  s.x = NULL;
  t.x = NULL;
  exit(0);
}
