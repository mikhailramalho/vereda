// RUN: -m32 --unwind 3 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --unwind 3 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// As mem_reuse_loop.c, but the earlier block is still live, so the next one
// cannot take its address (#1667).
#include <stdint.h>
#include <stdlib.h>

void reach_error(void) { exit(42); }

int main(void) {
  int *blocks[2] = {0, 0};
  uintptr_t prev = 0;
  for (int i = 0; i < 2; i++) {
    int *p = malloc(4);
    if (!p) break;
    uintptr_t a = (uintptr_t)p;
    if (a == prev) reach_error();
    prev = a;
    blocks[i] = p;
  }
  free(blocks[0]);
  free(blocks[1]);
  return 0;
}
