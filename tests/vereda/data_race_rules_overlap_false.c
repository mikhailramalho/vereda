// Symbolic elements: a wide write covers the field the other thread writes.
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
union f { struct { int x, y; } s; long long w; } f[4];
static int pick(void) { int i = __VERIFIER_nondet_int(); if (i < 0 || i > 3) abort(); return i; }
void *w(void *arg) {
  f[pick()].w = 1;
  return 0;
}
void *v(void *arg) {
  f[pick()].s.y = 1;
  return 0;
}
int main(void) {
  pthread_t t, u;
  
  pthread_create(&t, 0, w, 0);
  pthread_create(&u, 0, v, 0);
  pthread_join(t, 0);
  pthread_join(u, 0);
  return 0;
}
