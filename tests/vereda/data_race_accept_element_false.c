// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT: ^UNKNOWN$
// The execution engine refuses this synchronization layout; the static proof
// must still refuse the real race.
// EXPECT-NOT: Static race check
#include <pthread.h>
pthread_mutex_t locks[2] = {PTHREAD_MUTEX_INITIALIZER,
                            PTHREAD_MUTEX_INITIALIZER};
int shared;
static void *worker(void *arg) {
  (void)arg;
  pthread_mutex_t *m = arg ? &locks[1] : &locks[0];
  pthread_mutex_lock(m);
  shared = 1;
  pthread_mutex_unlock(m);
  return 0;
}
int main(void) {
  pthread_t ids[2];
  pthread_create(&ids[0], 0, worker, 0);
  pthread_create(&ids[1], 0, worker, &shared);
  pthread_join(ids[0], 0);
  pthread_join(ids[1], 0);
  return 0;
}
