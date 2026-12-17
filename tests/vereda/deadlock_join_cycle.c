// RUN: --deadlock-check
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: deadlock: every live thread is blocked
// EXPECT: Thread 0 blocked in pthread_join
// EXPECT: Thread 1 blocked in pthread_mutex_lock
#include <pthread.h>

pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;

void *worker(void *arg) {
  pthread_mutex_lock(&m);
  return 0;
}

int main(void) {
  pthread_t t;
  pthread_mutex_lock(&m);
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
}
