// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT: Static race check
// EXPECT: ^TRUE$
// The shared lock has an index beyond one machine word. The branch drops
// all other locks at the merge. A helper inherits the converged set.
#include <pthread.h>

extern int __VERIFIER_nondet_int(void);
static pthread_mutex_t locks[65];
static int x;
static void write_x(void) { x++; }
#define FOUR(F, I) F(I) F((I) + 1) F((I) + 2) F((I) + 3)
#define SIXTEEN(F, I) FOUR(F, I) FOUR(F, (I) + 4) FOUR(F, (I) + 8) FOUR(F, (I) + 12)
#define ALL(F) SIXTEEN(F, 0) SIXTEEN(F, 16) SIXTEEN(F, 32) SIXTEEN(F, 48)
#define LOCK(I) pthread_mutex_lock(&locks[I]);
#define UNLOCK(I) pthread_mutex_unlock(&locks[I]);

static void *worker(void *p) {
  ALL(LOCK)
  LOCK(64)
  int early = __VERIFIER_nondet_int();
  if (early) {
    ALL(UNLOCK)
  }
  write_x();
  if (!early) {
    ALL(UNLOCK)
  }
  UNLOCK(64)
  return 0;
}
int main(void) {
  pthread_t a, b;
  pthread_create(&a, 0, worker, 0);
  pthread_create(&b, 0, worker, 0);
  pthread_join(a, 0);
  pthread_join(b, 0);
}
