// RUN: --force-malloc-success --property-file %S/properties/unreach-call.prp
// RUN: -m32 --force-malloc-success --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include "thread_heap_reuse.h"

int main(void) {
  release_worker_block();
  void *p = malloc(8);
  void *q = malloc(8);
  // Neither the worker's old capacity nor the later free allows overlap.
  if ((uintptr_t)p == (uintptr_t)q) reach_error();
  free(p);
  free(q);
  void *r = malloc(17);
  if ((uintptr_t)r == saved) reach_error();
  free(r);
  return 0;
}
