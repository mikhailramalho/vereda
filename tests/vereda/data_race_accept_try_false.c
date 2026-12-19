// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT: ^FALSE_DATARACE$
// EXPECT-NOT: Static race check
#include <pthread.h>
pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
int shared;
static void *worker(void *arg) {
  (void)arg;
  if (pthread_mutex_trylock(&lock) == 0) {
    shared = 1;
    pthread_mutex_unlock(&lock);
  } else {
    shared = 2;
  }
  return 0;
}
int main(void) {
  pthread_t ids[2];
  pthread_create(&ids[0], 0, worker, 0);
  pthread_create(&ids[1], 0, worker, 0);
  pthread_join(ids[0], 0);
  pthread_join(ids[1], 0);
  return 0;
}
