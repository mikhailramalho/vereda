// realloc deallocates the old object where it succeeds (C17 7.22.3.5p2),
// so a read through the old pointer then fails; where it fails the old
// object stays, and the read through p there passes.
// RUN: -m64 --multi-property
// RUN: -m32 --multi-property
// EXPECT: ^  FAILED       \[main\.invalidated-dynamic-object\.\d+\]  line 24  dereference failure: invalidated dynamic object$
// EXPECT-NOT: FAILED .*line 19  dereference failure: invalidated dynamic object$
// EXPECT: ^VERIFICATION FAILED$
#include <stdlib.h>

int main(void) {
  char *p = malloc(4);
  if (!p)
    return 0;
  p[0] = 'a';
  p[1] = 'b';
  char *q = realloc(p, 8);
  if (!q) {
    int r = p[0] == 'a';
    free(p);
    return r;
  }
  q[4] = 'c';
  return q[0] + p[1];
}
