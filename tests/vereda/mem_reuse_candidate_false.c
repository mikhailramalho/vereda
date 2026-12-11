// RUN: --property-file %S/properties/unreach-call.prp
// RUN: -m32 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// A later allocation may reuse a freed start, so distinctness is not universal.
#include <stdint.h>
#include <stdlib.h>
void reach_error(void) { abort(); }
int main(void) {
  void *p = malloc(16);
  if (!p) return 0;
  uintptr_t old = (uintptr_t)p;
  free(p);
  void *q = malloc(16);
  if (!q) return 0;
  if ((uintptr_t)q == old) reach_error();
  free(q);
  return 0;
}
