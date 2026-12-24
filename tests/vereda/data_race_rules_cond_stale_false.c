// A value read before the wait is stale after it.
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
  int mine = turn == 0;
  if (!mine) pthread_cond_wait(&c, &m);
  else { turn = 1; pthread_mutex_unlock(&m); x++; pthread_mutex_lock(&m); pthread_cond_wait(&c, &m); }
  turn = 0;
  pthread_mutex_unlock(&m);
  if (!mine) x++;
  return 0;
}
int main(void) {
  pthread_t t, u;
  
  pthread_create(&t, 0, a, 0);
  pthread_create(&u, 0, a, 0);
  pthread_join(t, 0);
  pthread_join(u, 0);
  return 0;
}
