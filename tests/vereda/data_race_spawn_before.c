// RUN: --property no-data-race --unwind 3
// EXPECT: Static race check
// EXPECT: ^TRUE$
#include <pthread.h>
int shared;
static void *reader(void *arg) {
  volatile int snapshot = shared;
  return 0;
}

int main(void) {
  pthread_t t;
  shared = 1;
  pthread_create(&t, 0, reader, 0);
  return 0;
}
