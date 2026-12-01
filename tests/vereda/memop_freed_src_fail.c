// memcpy from a freed heap object fails as a read of it does.
// RUN: -m64
// RUN: -m32
// EXPECT: ^  FAILED       \[main\.invalidated-dynamic-object\.1\]  line 15  dereference failure: invalidated dynamic object$
// EXPECT: ^VERIFICATION FAILED$
#include <stdlib.h>
#include <string.h>

int main(void) {
  char a[8];
  char *p = malloc(8);
  if (!p)
    return 0;
  free(p);
  memcpy(a, p, 8);
  return a[0];
}
