// RUN: -m32 --unwind 4 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --unwind 4 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// realloc preserves pointer bytes even when its IR root changes (#1677).
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
void reach_error(void) { exit(42); }
int main(void) {
  int *p = malloc(4);
  if (!p) return 0;
  int **slot = malloc(sizeof p);
  if (!slot) { free(p); return 0; }
  *slot = p;
  void *grown = realloc(slot, 2 * sizeof p);
  if (!grown) { free(slot); free(p); return 0; }
  slot = grown;
  
  int *q = malloc(4);
  uintptr_t bits;
  memcpy(&bits, slot, sizeof bits);
  if (q && bits == (uintptr_t)q) reach_error();
  free(slot);
  free(q);
  free(p);
  return 0;
}
