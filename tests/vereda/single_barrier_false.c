// NATIVE: BLOCK
// RUN: -m32 --property=termination
// RUN: -m32 --property=termination -DWITH_MUTEX
// RUN: -m64 --property=termination
// RUN: -m64 --property=termination -DWITH_MUTEX
// EXPECT: ^VERIFICATION FAILED$
#include <pthread.h>

pthread_barrier_t b;
#ifdef WITH_MUTEX
pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;
#endif
int main(void) {
  pthread_barrier_init(&b, 0, 2);
#ifdef WITH_MUTEX
  pthread_mutex_lock(&m);
  pthread_mutex_unlock(&m);
#endif
  pthread_barrier_wait(&b);
  pthread_barrier_destroy(&b);
  return 0;
}
