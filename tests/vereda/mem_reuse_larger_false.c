// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^FALSE_REACH$
#include <stdint.h>
#include <stdlib.h>

void reach_error(void) { abort(); }

int main(void) {
  void *p = malloc(16);
  uintptr_t saved = (uintptr_t)p;
  free(p);
  void *q = malloc(24);
  if (q && (uintptr_t)q == saved) reach_error();
  free(q);
  return 0;
}
