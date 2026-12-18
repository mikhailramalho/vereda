// RUN: --property-file %S/properties/unreach-call.prp
// RUN: -m32 --property-file %S/properties/unreach-call.prp
// EXPECT: ^FALSE_REACH$
#include "thread_heap_reuse.h"

int main(void) {
  release_worker_block();
  // Main is built first but can reuse the worker's released block.
  void *p = malloc(24);
  if (p && (uintptr_t)p == saved) reach_error();
  free(p);
  return 0;
}
