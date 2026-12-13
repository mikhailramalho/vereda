// RUN: -m32 --unwind 3 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --unwind 3 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// A pointer rebuilt from a saved address and compared with a later block's:
// InstCombine must not fold the rebuilt pointer back to the freed one (#1667).
#include <stdint.h>
#include <stdlib.h>

void reach_error(void) { exit(42); }

int main(void) {
  int *p = malloc(4);
  if (!p) return 0;
  uintptr_t a = (uintptr_t)p;
  free(p);
  int *q = malloc(4);
  if (!q) return 0;
  if ((int *)a == q) reach_error();
  free(q);
  return 0;
}
