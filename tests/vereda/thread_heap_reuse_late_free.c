// RUN: --force-malloc-success --property-file %S/properties/unreach-call.prp
// RUN: -m32 --force-malloc-success --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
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
  void *p = malloc(16);
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
  // The worker cannot use main's block before main releases it.
  if ((uintptr_t)p == saved) reach_error();
  free(p);
  return 0;
}
