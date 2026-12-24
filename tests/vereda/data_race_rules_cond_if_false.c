// Waiting under an if lets a wake-up without a signal pass the test.
// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT-NOT: Static race check|Protocol invariant excludes every conflicting access pair
// EXPECT: ^FALSE_DATARACE$
#include <pthread.h>
#include <stdlib.h>
#include <stdatomic.h>
extern int __VERIFIER_nondet_int(void);
extern void abort(void);
pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER, n = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t c = PTHREAD_COND_INITIALIZER;
int x, turn;
void *a(void *arg) {
  pthread_mutex_lock(&m);
  while (turn != 0) pthread_cond_wait(&c, &m);
  pthread_mutex_unlock(&m);
  x++;
  pthread_mutex_lock(&m);
  turn = 2;
  pthread_cond_broadcast(&c);
  pthread_mutex_unlock(&m);
  return 0;
}
void *b(void *arg) {
  pthread_mutex_lock(&m);
  if (turn != 1) pthread_cond_wait(&c, &m);
  pthread_mutex_unlock(&m);
  x++;
  pthread_mutex_lock(&m);
  turn = 0;
  pthread_cond_broadcast(&c);
  pthread_mutex_unlock(&m);
  return 0;
}
int main(void) {
  pthread_t t, u;
  
  pthread_create(&t, 0, a, 0);
  pthread_create(&u, 0, b, 0);
  pthread_join(t, 0);
  pthread_join(u, 0);
  return 0;
}
