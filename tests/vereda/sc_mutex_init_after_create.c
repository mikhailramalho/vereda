// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN
// On one path main initializes the mutex only after starting the worker,
// which may lock it first. The worker must not inherit that initialization.
#include <pthread.h>
#include "../concurrency_native.h"
struct entry { int refs; pthread_mutex_t m; } cache[2];
void *worker(void *arg) {
  pthread_mutex_lock(&cache[1].m);
  cache[1].refs++;
  pthread_mutex_unlock(&cache[1].m);
  return 0;
}
int main(void) {
  pthread_t t;
  int early = __VERIFIER_nondet_int();
  if (early) pthread_mutex_init(&cache[1].m, 0);
  pthread_create(&t, 0, worker, 0);
  if (!early) pthread_mutex_init(&cache[1].m, 0);
  pthread_join(t, 0);
  return 0;
}
