// RUN: --property termination --unwind 3
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: weakly fair repeated SC state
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
