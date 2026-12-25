// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// As mem_reuse_inside_false.c, but the large block is still live.
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

void reach_error(void) { abort(); }

int main(void) {
  char *p = malloc(4000), *guard = malloc(16);
  if (!p || !guard) return 0;
  uintptr_t start = (uintptr_t)p;
  *p = 1;
  char *first = malloc(1000), *q = malloc(1000);
  if (!first || !q) return 0;
  if ((uintptr_t)q > start && (uintptr_t)q < start + 4000) reach_error();
  return 0;
}
