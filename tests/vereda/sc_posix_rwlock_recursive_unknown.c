// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN
// A thread taking the read lock twice needs a per-thread count.
#include <pthread.h>
pthread_rwlock_t l = PTHREAD_RWLOCK_INITIALIZER;
void *worker(void *p) { return 0; }
int main(void) { pthread_t t; pthread_create(&t, 0, worker, 0);
  pthread_rwlock_rdlock(&l); pthread_rwlock_rdlock(&l);
  pthread_rwlock_unlock(&l); pthread_rwlock_unlock(&l); pthread_join(t, 0); }
