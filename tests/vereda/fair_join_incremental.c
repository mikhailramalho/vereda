// RUN: --property termination --max-k-step 4
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: weakly fair repeated SC state
#include <pthread.h>

volatile unsigned x = 7;

void *worker(void *arg) {
  for (;;) x = (x + 1) % 3;
  return 0;
}

int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
}
