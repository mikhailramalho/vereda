// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^FALSE_REACH$
// memcmp reads the bytes of both pointers.
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

void reach_error(void) { abort(); }

int main(void) {
  int *p = malloc(4);
  if (!p) return 0;
  int *saved = p;
  free(p);
  int *q = malloc(4);
  if (!q) return 0;
  if (memcmp(&saved, &q, sizeof q) == 0) reach_error();
  return 0;
}
