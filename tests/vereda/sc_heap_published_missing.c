// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN
// A pointer store on only one branch cannot justify both initialization paths.
#include <pthread.h>
#include <stdlib.h>
#include "../concurrency_native.h"

static pthread_mutex_t *lock;

static void *worker(void *arg) {
  return 0;
}

int main(void) {
  pthread_mutex_t *p = malloc(sizeof *p);
  if (!p) return 0;
  if (__VERIFIER_nondet_int()) lock = p;
  pthread_mutex_init(lock, 0);
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
  return 0;
}
