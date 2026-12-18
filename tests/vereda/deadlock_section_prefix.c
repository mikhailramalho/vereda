// RUN: --deadlock-check
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: deadlock: every live thread is blocked
// A returning owner leaves a waiter blocked on the path without release.
#include <pthread.h>

pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;
int x;

void *worker(void *arg) {
  pthread_mutex_lock(&m);
  if (++x == 1) return 0;
  pthread_mutex_unlock(&m);
  return 0;
}

int main(void) {
  pthread_t a, b;
  pthread_create(&a, 0, worker, 0);
  pthread_create(&b, 0, worker, 0);
  pthread_join(a, 0);
  pthread_join(b, 0);
}
