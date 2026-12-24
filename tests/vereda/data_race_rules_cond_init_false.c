// The condition variable is initialized after a thread may use it.
// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT-NOT: Static race check|Protocol invariant excludes every conflicting access pair
// EXPECT: ^UNKNOWN
#include <pthread.h>
#include <stdlib.h>
#include <stdatomic.h>
extern int __VERIFIER_nondet_int(void);
extern void abort(void);
pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER, n = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t c = PTHREAD_COND_INITIALIZER;
int x, turn;
void *a(void *arg) {
  pthread_mutex_lock(&m); pthread_cond_signal(&c); pthread_mutex_unlock(&m);
  return 0;
}
int main(void) {
  pthread_t t;
  pthread_create(&t, 0, a, 0);
  pthread_cond_init(&c, 0);
  pthread_join(t, 0);
  return 0;
}
