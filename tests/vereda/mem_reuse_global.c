// RUN: -m32 --unwind 3 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --unwind 3 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// The integer address survives free through a global (#1667).
#include <stdint.h>
#include <stdlib.h>

void reach_error(void) { exit(42); }
uintptr_t g;

int main(void) {
  int *p = malloc(4);
  if (!p) return 0;
  g = (uintptr_t)p;
  free(p);
  int *q = malloc(4);
  if (!q) return 0;
  if ((uintptr_t)q == g) reach_error();
  free(q);
  return 0;
}
