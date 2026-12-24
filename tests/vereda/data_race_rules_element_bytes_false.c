// An ordinary write lands on a mutex chosen by a symbolic index.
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
struct e { int d; pthread_mutex_t k; } a[3];
static int pick(void) { int i = __VERIFIER_nondet_int(); if (i < 0 || i > 2) abort(); return i; }
void *w(void *arg) {
  int i = pick();
  pthread_mutex_lock(&a[i].k); pthread_mutex_unlock(&a[i].k);
  return 0;
}
void *v(void *arg) {
  int i = pick();
  ((char *)&a[i])[8] = 0;
  return 0;
}
int main(void) {
  pthread_t t, u;
  for (int i = 0; i < 3; i++) pthread_mutex_init(&a[i].k, 0);
  pthread_create(&t, 0, w, 0);
  pthread_create(&u, 0, v, 0);
  pthread_join(t, 0);
  pthread_join(u, 0);
  return 0;
}
