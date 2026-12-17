// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN
// Only statically initialized read-write locks are modelled.
#include <pthread.h>
void *worker(void *p) { return 0; }
int main(void) { pthread_t t; pthread_rwlock_t l; pthread_rwlock_init(&l, 0);
  pthread_create(&t, 0, worker, 0);
  pthread_rwlock_rdlock(&l); pthread_rwlock_unlock(&l); pthread_join(t, 0); }
