// RUN: --property no-data-race
// EXPECT: Static race check
// EXPECT: ^TRUE$
// A completed worker and a later instance of it cannot overlap.
#include <pthread.h>

int shared;
static void *worker(void *arg) {
  ++shared;
  return 0;
}

int main(void) {
  pthread_t first, second;
  pthread_create(&first, 0, worker, 0);
  pthread_join(first, 0);
  pthread_create(&second, 0, worker, 0);
  return 0;
}
