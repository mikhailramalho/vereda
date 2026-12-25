// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN: incomplete: unsupported: excluded operation in threaded program .*; sequential prefix stopped at execution beyond unsupported call pthread_create$
// Discard the failed SC encoding's fresh read; a prefix cannot pass the spawn.
#define _GNU_SOURCE
#include <pthread.h>
#include <stdlib.h>
#include "../concurrency_native.h"
int x;
void *worker(void *a) {
  void *p = malloc(4);
  x = 1;
  free(p);
  (void)pthread_getconcurrency();
  return 0;
}
int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
  if (x != 1) reach_error();
  return 0;
}
