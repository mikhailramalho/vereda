// RUN: --property-file %S/properties/no-data-race.prp
// EXPECT: ^FALSE_DATARACE$
// A failed trylock leaves the worker's write unprotected.
#include <pthread.h>

pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
int shared;

static void *worker(void *arg) {
  if (pthread_mutex_trylock(&lock))
    shared = 1;
  else
    pthread_mutex_unlock(&lock);
  return 0;
}

int main(void) {
  pthread_t t;
  pthread_mutex_lock(&lock);
  pthread_create(&t, 0, worker, 0);
  shared = 2;
  pthread_mutex_unlock(&lock);
  return 0;
}
