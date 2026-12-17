// RUN: --property termination --unwind 3
// EXPECT: ^VERIFICATION UNKNOWN: incomplete finite thread-program coverage
#include <pthread.h>

void *worker(void *arg) {
  for (;;) {}
  return 0;
}

int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  return 0;
}
