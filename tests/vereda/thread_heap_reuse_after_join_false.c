// RUN: --force-malloc-success --property-file %S/properties/unreach-call.prp
// RUN: -m32 --force-malloc-success --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
#include <pthread.h>
#include <stdint.h>
#include <stdlib.h>

extern void reach_error(void);
static uintptr_t saved;

static void *worker(void *arg) {
  void *p = malloc(16);
  saved = (uintptr_t)p;
  free(p);
  return 0;
}

int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
  // Main is built first but can reuse the worker's released block.
  void *p = malloc(8);
  if ((uintptr_t)p == saved) reach_error();
  free(p);
  return 0;
}
