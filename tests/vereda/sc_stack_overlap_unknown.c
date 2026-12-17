// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN
#include <pthread.h>
#include "../concurrency_native.h"
struct record { int value; pthread_mutex_t lock; };
void *worker(void *arg) {
  struct record *r = arg;
  if (!__VERIFIER_nondet_int()) ((unsigned char *)&r->lock)[1] = 0;
  return 0;
}
int main(void) {
  struct record r;
  pthread_t t;
  pthread_mutex_init(&r.lock, 0);
  pthread_create(&t, 0, worker, &r);
  pthread_join(t, 0);
  pthread_mutex_destroy(&r.lock);
}
