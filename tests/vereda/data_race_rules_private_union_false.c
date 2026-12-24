// A local's address travels as an integer.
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
union u { int *p; unsigned long n; };
atomic_ulong shared;
void *w(void *arg) {
  int l = 0;
  union u v;
  v.n = atomic_load(&shared);
  if (v.n) *v.p = 1;
  v.p = &l;
  atomic_store(&shared, v.n);
  l = 2;
  atomic_store(&shared, 0);
  return 0;
}
int main(void) {
  pthread_t t[2];
  for (int i = 0; i < 2; i++) pthread_create(&t[i], 0, w, 0);
  pthread_join(t[0], 0);
  pthread_join(t[1], 0);
  return 0;
}
