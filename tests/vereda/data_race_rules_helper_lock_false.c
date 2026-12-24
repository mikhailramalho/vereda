// The helper takes the lock on one of its two paths only.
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
static void take(int k) { if (k) pthread_mutex_lock(&m); }
void *w(void *arg) {
  int k = __VERIFIER_nondet_int();
  take(k);
  x++;
  if (k) pthread_mutex_unlock(&m);
  return 0;
}
int main(void) {
  pthread_t t, u;
  
  pthread_create(&t, 0, w, 0);
  pthread_create(&u, 0, w, 0);
  pthread_join(t, 0);
  pthread_join(u, 0);
  return 0;
}
