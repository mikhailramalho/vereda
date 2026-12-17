// RUN: --property termination --unwind 3
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A single acquisition changes ownership. A second acquisition blocks.
#include <pthread.h>

pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;

void *worker(void *arg) {
  return 0;
}

int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  for (;;) {
    pthread_mutex_lock(&m);
  }
}
