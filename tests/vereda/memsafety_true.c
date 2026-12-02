// RUN: --property-file %S/properties/valid-memsafety.prp
// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^TRUE$
// EXPECT-NOT: ^UNKNOWN$
// valid-memsafety with no violation found is TRUE, though memory tracking is
// not checked. A failing assertion does not count.
#include <stdlib.h>
extern void __VERIFIER_assert(int);
int main(void) {
  int *p = malloc(2 * sizeof(int));
  if (!p)
    return 0;
  p[0] = 1;
  p[1] = 2;
  __VERIFIER_assert(p[0] == 2);
  free(p);
  return 0;
}
