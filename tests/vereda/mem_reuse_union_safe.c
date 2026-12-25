// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// As mem_reuse_union_false.c, but the first block is still live.
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

void reach_error(void) { abort(); }

union word { int *p; uintptr_t u; };

int main(void) {
  union word *a = malloc(sizeof *a), *b = malloc(sizeof *b);
  int *p = malloc(4);
  if (!a || !b || !p) return 0;
  a->p = p;
  int *q = malloc(4);
  if (!q) return 0;
  b->p = q;
  if (a->u == b->u) reach_error();
  free(p);
  free(q);
  return 0;
}
