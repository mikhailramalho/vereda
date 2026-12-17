// RUN: --property termination --unwind 3
// EXPECT: ^VERIFICATION UNKNOWN: incomplete finite thread-program coverage
#include <pthread.h>

void *worker(void *arg) {
  for (unsigned i = 0; i < 10; ++i) {}
  return 0;
}

int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
}
