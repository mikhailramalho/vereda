// RUN: --property-file %S/properties/unreach-call.prp
// RUN: -m32 --property-file %S/properties/unreach-call.prp
// EXPECT: ^FALSE_REACH$
// Main's second block can start inside the worker's released one.
#define BLOCK 4000
#include "thread_heap_reuse.h"

int main(void) {
  release_worker_block();
  char *p = malloc(1000), *q = malloc(1000);
  if (!saved || !p || !q) return 0;
  if ((uintptr_t)q > saved && (uintptr_t)q < saved + BLOCK) reach_error();
  free(p);
  free(q);
  return 0;
}
