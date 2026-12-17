// RUN: --property termination --unwind 3
// EXPECT: ^VERIFICATION UNKNOWN: incomplete finite thread-program coverage
#include <pthread.h>

volatile unsigned x;

void *worker(void *arg) {
  while (x < 10) ++x;
  return 0;
}

int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
}
