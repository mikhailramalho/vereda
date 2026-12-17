// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A writer cannot run between two reads under the read lock.
#include <pthread.h>
#ifdef VEREDA_NATIVE
#include <stdlib.h>
static void reach_error(void) { _Exit(42); }
#else
extern void reach_error(void);
#endif
pthread_rwlock_t l = PTHREAD_RWLOCK_INITIALIZER; int x;
void *worker(void *p) { pthread_rwlock_wrlock(&l); x = 1; x = 0; pthread_rwlock_unlock(&l); return 0; }
int main(void) { pthread_t t; pthread_create(&t, 0, worker, 0);
  pthread_rwlock_rdlock(&l); int a = x, b = x; pthread_rwlock_unlock(&l);
  if (a != b) reach_error(); pthread_join(t, 0); }
