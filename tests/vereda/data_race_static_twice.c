// RUN: --property no-data-race --unwind 3
// EXPECT: ^FALSE_DATARACE$
// EXPECT-NOT: Static race
#include <pthread.h>

int shared;
static void *write_shared(void *arg) {
  shared = 1;
  return 0;
}

int main(void) {
  pthread_t first;
  pthread_t second;
  pthread_create(&first, 0, write_shared, 0);
  pthread_create(&second, 0, write_shared, 0);
  return 0;
}
