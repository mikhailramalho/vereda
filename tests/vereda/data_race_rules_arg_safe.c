// A small integer passed as the thread argument picks each thread's turn.
// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT: Protocol invariant excludes every conflicting access pair
// EXPECT: ^TRUE$
#include <pthread.h>
#include <stdlib.h>
#include <stdatomic.h>
extern int __VERIFIER_nondet_int(void);
extern void abort(void);
pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER, n = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t c = PTHREAD_COND_INITIALIZER;
int x, turn;
atomic_int t0 = 1;
void *w(void *arg) {
  int me = (int)(long)arg;
  for (int i = 0; i < 1000; i++) {
    while (atomic_load(&t0) != me) {}
    x++;
    atomic_store(&t0, me == 1 ? 2 : 1);
  }
  return 0;
}
int main(void) {
  pthread_t t, u;
  pthread_create(&t, 0, w, (void *)1L);
  pthread_create(&u, 0, w, (void *)2L);
  pthread_join(t, 0);
  pthread_join(u, 0);
  return 0;
}
