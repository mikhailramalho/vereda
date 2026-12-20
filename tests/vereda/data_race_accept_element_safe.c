// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT: Static race check
// EXPECT: ^TRUE$
#include <pthread.h>
pthread_mutex_t locks[2] = {PTHREAD_MUTEX_INITIALIZER,
                            PTHREAD_MUTEX_INITIALIZER};
int shared;
static void *worker(void *arg) {
  (void)arg;
  pthread_mutex_t *m = &locks[0];
  pthread_mutex_lock(m);
  shared = 1;
  pthread_mutex_unlock(m);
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
