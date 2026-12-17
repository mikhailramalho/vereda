// RUN: --property termination --unwind 1
// EXPECT: ^VERIFICATION UNKNOWN: incomplete finite thread-program coverage
// A single toggle reaches a cut with a different shared value.
#include <pthread.h>

volatile unsigned x;

void *worker(void *arg) {
  for (;;) x ^= 1;
  return 0;
}

int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
}
