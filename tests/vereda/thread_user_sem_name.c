// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT: ^TRUE$
#include <pthread.h>
static int shared;
static pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
// Deliberately use a library spelling with a program-defined signature.
void sem_post(void) { ++shared; }
static void sem_wait_permit(void) { sem_post(); }
static void *worker(void *unused) {
  pthread_mutex_lock(&mutex);
  sem_wait_permit();
  pthread_mutex_unlock(&mutex);
  return 0;
}
int main(void) {
  pthread_t a, b;
  pthread_create(&a, 0, worker, 0);
  pthread_create(&b, 0, worker, 0);
  pthread_join(a, 0);
  pthread_join(b, 0);
  return 0;
}
