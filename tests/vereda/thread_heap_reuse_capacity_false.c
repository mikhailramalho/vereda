// RUN: --force-malloc-success --property-file %S/properties/unreach-call.prp
// RUN: -m32 --force-malloc-success --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
#include "thread_heap_reuse.h"

int main(void) {
  release_worker_block();
  void *p = malloc(8);
  uintptr_t middle = (uintptr_t)p;
  free(p);
  void *q = malloc(16);
  if (saved == middle && middle == (uintptr_t)q) reach_error();
  free(q);
  return 0;
}
