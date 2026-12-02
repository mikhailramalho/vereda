// A new allocation after free may get the freed address (glibc reuses it),
// but p still points into the freed object: reading through it fails.
// RUN: -m64
// RUN: -m32
// EXPECT: ^  FAILED       \[main\.invalidated-dynamic-object\.\d+\]  line 20  dereference failure: invalidated dynamic object$
// EXPECT: ^VERIFICATION FAILED$
#include <stdlib.h>

int main(void) {
  int *p = malloc(sizeof(int));
  if (!p)
    return 0;
  *p = 1;
  free(p);
  int *q = malloc(sizeof(int));
  if (!q)
    return 0;
  *q = 2;
  int r = *q;
  return r + *p;
}
