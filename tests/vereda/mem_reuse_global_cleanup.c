// RUN: -m32 --unwind 3 --property-file %S/properties/valid-memcleanup.prp
// RUN: -m64 --unwind 3 --property-file %S/properties/valid-memcleanup.prp
// EXPECT: ^VERIFICATION FAILED$
// Only reuse of the saved address leaks q (#1667).
#include <stdint.h>
#include <stdlib.h>

uintptr_t g;

int main(void) {
  int *p = malloc(4);
  if (!p) return 0;
  g = (uintptr_t)p;
  free(p);
  int *q = malloc(4);
  if (!q) return 0;
  if ((uintptr_t)q == g) return 1;
  free(q);
  return 0;
}
