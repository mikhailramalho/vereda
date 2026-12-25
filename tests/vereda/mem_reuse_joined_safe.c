// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Two live blocks taken from joined freed ones never overlap.
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

void reach_error(void) { abort(); }

int main(void) {
  char *p = malloc(2000), *r = malloc(2000), *guard = malloc(16);
  if (!p || !r || !guard) return 0;
  uintptr_t end = (uintptr_t)p + 2000;
  free(p);
  free(r);
  char *q = malloc(3500), *s = malloc(100);
  if (!q || !s) return 0;
  if ((uintptr_t)q < (uintptr_t)s + 100 && (uintptr_t)s < (uintptr_t)q + 3500) reach_error();
  return 0;
}
