// RUN: --property-file %S/properties/no-data-race.prp
// EXPECT: Static race check
// EXPECT: ^TRUE$
#include <pthread.h>
#include <stdatomic.h>

pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
int shared, cells[2];
atomic_int counter;

static void *worker(void *arg) {
  pthread_mutex_lock(&lock);
  shared += cells[0];
  pthread_mutex_unlock(&lock);
  ++counter;
  return 0;
}

int main(void) {
  pthread_t t;
  cells[0] = 1;
  pthread_create(&t, 0, worker, 0);
  cells[1] = cells[0];
  pthread_mutex_lock(&lock);
  shared = 2;
  pthread_mutex_unlock(&lock);
  ++counter;
  pthread_join(t, 0);
  return shared;
}
