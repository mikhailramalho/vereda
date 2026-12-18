// RUN: --force-malloc-success --property-file %S/properties/unreach-call.prp
// RUN: -m32 --force-malloc-success --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include "thread_heap_reuse.h"

int main(void) {
  release_worker_block();
  void *p = malloc(8);
  void *q = malloc(8);
  // A later free cannot allow overlapping live objects.
  if ((uintptr_t)p == (uintptr_t)q) reach_error();
  free(p);
  void *r = malloc(64);
  if ((uintptr_t)r == saved && (uintptr_t)q - saved <= 64) reach_error();
  free(q);
  free(r);
  return 0;
}
