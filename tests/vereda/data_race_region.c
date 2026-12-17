// RUN: --property-file %S/properties/no-data-race.prp
// EXPECT: ^TRUE$
// The helper runs inside the outer atomic region in both threads.
#include <pthread.h>

extern void __VERIFIER_atomic_begin(void);
extern void __VERIFIER_atomic_end(void);

int shared;
static void increment(void) { ++shared; }

static void *worker(void *arg) {
  __VERIFIER_atomic_begin();
  increment();
  __VERIFIER_atomic_end();
  return 0;
}

int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  worker(0);
  pthread_join(t, 0);
  return shared;
}
