// RUN: --force-malloc-success --property-file %S/properties/unreach-call.prp
// RUN: -m32 --force-malloc-success --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include "thread_heap_reuse.h"

int main(void) {
  release_worker_block();
  int *p = calloc(1, sizeof(*p));
  // Reconstructing the saved address must pick the newer allocation.
  if ((uintptr_t)p == saved && (int *)saved != p) reach_error();
  free(p);
  return 0;
}
