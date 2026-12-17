// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// Two readers hold the lock together; the barrier makes this native run fail.
#include <pthread.h>
#ifdef VEREDA_NATIVE
#include <stdlib.h>
static void reach_error(void) { _Exit(42); }
#else
extern void reach_error(void);
#endif
pthread_rwlock_t l = PTHREAD_RWLOCK_INITIALIZER; pthread_barrier_t b; int x;
void *worker(void *p) { pthread_rwlock_rdlock(&l); x = 1; pthread_barrier_wait(&b);
  pthread_rwlock_unlock(&l); return 0; }
int main(void) { pthread_t t; pthread_barrier_init(&b, 0, 2); pthread_create(&t, 0, worker, 0);
  pthread_rwlock_rdlock(&l); pthread_barrier_wait(&b); if (x == 1) reach_error();
  pthread_rwlock_unlock(&l); pthread_join(t, 0); }
