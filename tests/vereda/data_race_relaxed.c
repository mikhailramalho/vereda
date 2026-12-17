// RUN: --property-file %S/properties/no-data-race.prp
// EXPECT: ^UNKNOWN$
// EXPECT-NOT: ^TRUE$
#include <pthread.h>

int shared;
static void *worker(void *arg) {
  __atomic_store_n(&shared, 1, __ATOMIC_RELAXED);
  return 0;
}

int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  return shared;
}
