// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT: Static race check
// EXPECT: ^TRUE$
#include <pthread.h>
pthread_mutex_t lock;
int shared;
static void *worker(void *arg) {
  (void)arg;
  pthread_mutex_lock(&lock);
  shared = 1;
  pthread_mutex_unlock(&lock);
  return 0;
}
static void initialize(void) { pthread_mutex_init(&lock, 0); }
int main(void) {
  pthread_t ids[2];
  initialize();
  pthread_create(&ids[0], 0, worker, 0);
  pthread_create(&ids[1], 0, worker, 0);
  pthread_join(ids[0], 0);
  pthread_join(ids[1], 0);
  return 0;
}
