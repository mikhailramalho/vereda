// RUN: --deadlock-check --unwind 2
// EXPECT: ^VERIFICATION UNKNOWN
#include <pthread.h>

void *worker(void *arg) {
  for (;;) {}
  return 0;
}

int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
}
