// RUN: --property no-data-race
// EXPECT-NOT: Static race
// EXPECT: ^FALSE_DATARACE$
// Overwriting the first handle means the join waits for the other thread.
#include <pthread.h>

int shared;
static void *worker(void *arg) {
  shared = 1;
  return 0;
}
static void *other(void *arg) { return 0; }

int main(void) {
  pthread_t first, second;
  pthread_create(&first, 0, worker, 0);
  pthread_create(&second, 0, other, 0);
  first = second;
  pthread_join(first, 0);
  return shared;
}
