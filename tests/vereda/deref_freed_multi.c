// Under --multi-property the path goes on past a failed check: both
// accesses after the free are reported, once each.
// RUN: -m64 --multi-property
// RUN: -m32 --multi-property
// EXPECT: ^  FAILED       \[main\.invalidated-dynamic-object\.1\]  line 18  dereference failure: invalidated dynamic object$
// EXPECT: ^  FAILED       \[main\.invalidated-dynamic-object\.2\]  line 19  dereference failure: invalidated dynamic object$
// EXPECT-NOT: invalidated-dynamic-object\.3
// EXPECT: ^VERIFICATION FAILED$
#include <stdlib.h>

int main(void) {
  int *p = malloc(2 * sizeof(int));
  if (!p)
    return 0;
  p[0] = 1;
  p[1] = 2;
  free(p);
  int a = p[0];
  p[1] = a;
  return 0;
}
