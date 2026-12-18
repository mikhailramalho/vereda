// RUN: --force-malloc-success --property-file %S/properties/unreach-call.prp
// RUN: -m32 --force-malloc-success --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include "thread_heap_reuse.h"

int main(void) {
  void *p = malloc(16);
  release_worker_block();
  // The worker cannot use main's block before main releases it.
  if ((uintptr_t)p == saved) reach_error();
  free(p);
  return 0;
}
