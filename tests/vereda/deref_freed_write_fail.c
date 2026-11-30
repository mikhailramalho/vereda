// A write through a pointer into a heap object the path freed fails, even
// when nothing reads what it wrote.
// RUN: -m64
// RUN: -m32
// EXPECT: ^  FAILED       \[main\.invalidated-dynamic-object\.1\]  line 15  dereference failure: invalidated dynamic object$
// EXPECT: ^VERIFICATION FAILED$
#include <stdlib.h>

int main(void) {
  char *p = malloc(8);
  if (!p)
    return 0;
  p[0] = 'a';
  free(p);
  p[3] = 'b';
  return 0;
}
