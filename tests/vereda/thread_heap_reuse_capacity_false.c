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
  void *p = malloc(8);
  uintptr_t middle = (uintptr_t)p;
  free(p);
  void *q = malloc(16);
  if (saved == middle && middle == (uintptr_t)q) reach_error();
  free(q);
  return 0;
}
