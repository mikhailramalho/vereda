// RUN: --property-file %S/properties/valid-memsafety.prp
// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^UNKNOWN$
// EXPECT-NOT: ^TRUE$
// valid-memsafety with no violation found is UNKNOWN, not TRUE: memory
// tracking and bounds are not checked. A failing assertion does not count.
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
