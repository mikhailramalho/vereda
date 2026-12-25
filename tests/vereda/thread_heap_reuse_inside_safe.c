// RUN: --property-file %S/properties/unreach-call.prp
// RUN: -m32 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Two live blocks taken from a worker's released one never overlap.
#define BLOCK 4000
#include "thread_heap_reuse.h"

int main(void) {
  release_worker_block();
  char *p = malloc(1000), *q = malloc(1000);
  if (!saved || !p || !q) return 0;
  if ((uintptr_t)q < (uintptr_t)p + 1000 && (uintptr_t)p < (uintptr_t)q + 1000) reach_error();
  free(p);
  free(q);
  return 0;
}
