// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: forgotten memory
// As leak_unread_member_safe.c, but p gets another value.
#include <stdlib.h>
struct S { char *x; long n; };
int main(void) {
  struct S s;
  char *p;
  s.n = 1;
  s.x = malloc(4);
  p = s.x;
  s.x = NULL;
  p = s.x;
  exit(0);
}
