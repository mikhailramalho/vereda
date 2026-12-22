// RUN: -m32 --unwind 3 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --unwind 3 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// The same converted address also participates in a subtraction with
// a different allocation. A fresh block may reuse the old address.
#include <stdint.h>
#include <stdlib.h>

void reach_error(void) { exit(42); }
volatile uintptr_t distance;

int main(void) {
  int *p = malloc(2 * sizeof(int));
  if (!p) return 0;
  uintptr_t old = (uintptr_t)p;
  distance = (uintptr_t)(p + 1) - old;
  free(p);
  int *q = malloc(2 * sizeof(int));
  if (!q) return 0;
  distance = (uintptr_t)(q + 1) - old;
  if (distance == sizeof(int)) reach_error();
  free(q);
  return 0;
}
