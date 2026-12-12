// RUN: -m32 --unwind 3 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --unwind 3 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// As mem_reuse_rebuilt.c, but the block the address came from is still live,
// so the later one cannot share it (#1667).
#include <stdint.h>
#include <stdlib.h>

void reach_error(void) { exit(42); }

int main(void) {
  int *p = malloc(4);
  if (!p) return 0;
  uintptr_t a = (uintptr_t)p;
  int *q = malloc(4);
  if (q && (int *)a == q) reach_error();
  free(q);
  free(p);
  return 0;
}
