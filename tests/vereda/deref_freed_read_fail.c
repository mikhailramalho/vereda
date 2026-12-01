// A read through a pointer into a heap object the path freed is undefined
// (C17 7.22.3.3p2 and 6.2.4p2): it fails as ESBMC's use after free.
// RUN: -m64
// RUN: -m32
// EXPECT: ^  FAILED       \[main\.invalidated-dynamic-object\.1\]  line 16  dereference failure: invalidated dynamic object$
// EXPECT: ^VERIFICATION FAILED$
#include <stdlib.h>

int main(void) {
  int *p = malloc(sizeof(int));
  if (!p)
    return 0;
  *p = 1;
  int r = *p;
  free(p);
  return r + *p;
}
