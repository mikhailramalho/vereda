// RUN: -m32 --unwind 3 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --unwind 3 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// A saved address converted back to a pointer may equal a later block's,
// once the block it came from is freed (#1667).
#include <stdint.h>
#include <stdlib.h>

void reach_error(void) { exit(42); }
uintptr_t g;

int main(void) {
  int *p = malloc(4);
  if (!p) return 0;
  g = (uintptr_t)p;
  free(p);
  int *q = malloc(4);
  if (!q) return 0;
  if ((int *)g == q) reach_error();
  free(q);
  return 0;
}
