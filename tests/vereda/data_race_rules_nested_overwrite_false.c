// The handle is overwritten before the join.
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
void *child(void *arg) { x++; return 0; }
void *idle(void *arg) { return 0; }
void *w(void *arg) {
  pthread_t v, o;
  pthread_create(&v, 0, child, 0);
  pthread_create(&o, 0, idle, 0);
  v = o;
  pthread_join(v, 0);
  return 0;
}
int main(void) {
  pthread_t t;
  pthread_create(&t, 0, w, 0);
  pthread_join(t, 0);
  x++;
  return 0;
}
