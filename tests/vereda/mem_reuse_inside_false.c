// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^FALSE_REACH$
// The second block taken from the freed one starts inside it.
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

void reach_error(void) { abort(); }

int main(void) {
  char *p = malloc(4000), *guard = malloc(16);
  if (!p || !guard) return 0;
  uintptr_t start = (uintptr_t)p;
  free(p);
  char *first = malloc(1000), *q = malloc(1000);
  if (!first || !q) return 0;
  if ((uintptr_t)q > start && (uintptr_t)q < start + 4000) reach_error();
  return 0;
}
