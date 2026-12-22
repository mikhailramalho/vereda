// RUN: --property no-data-race --unwind 3
// EXPECT-NOT: Static race
// EXPECT: ^FALSE_DATARACE$
#include <pthread.h>
int shared;
static void *reader(void *arg) {
  volatile int snapshot = shared;
  return 0;
}

int main(void) {
  pthread_t t;
  for (int i = 0; i < 2; ++i) {
    shared = i;
    pthread_create(&t, 0, reader, 0);
  }
  return 0;
}
