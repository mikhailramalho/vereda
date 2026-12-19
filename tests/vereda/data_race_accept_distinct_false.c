// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT: ^UNKNOWN$
// EXPECT-NOT: Static race check
// Both pointers resolve uniquely, but different elements are different locks.
// Execution currently refuses the array layout; the real race must not prove.
#include <pthread.h>

pthread_mutex_t locks[2] = {PTHREAD_MUTEX_INITIALIZER,
                            PTHREAD_MUTEX_INITIALIZER};
int shared;

static void *first(void *arg) {
  (void)arg;
  pthread_mutex_lock(&locks[0]);
  shared = 1;
  pthread_mutex_unlock(&locks[0]);
  return 0;
}

static void *second(void *arg) {
  (void)arg;
  pthread_mutex_lock(&locks[1]);
  shared = 2;
  pthread_mutex_unlock(&locks[1]);
  return 0;
}

int main(void) {
  pthread_t ids[2];
  pthread_create(&ids[0], 0, first, 0);
  pthread_create(&ids[1], 0, second, 0);
  pthread_join(ids[0], 0);
  pthread_join(ids[1], 0);
  return 0;
}
