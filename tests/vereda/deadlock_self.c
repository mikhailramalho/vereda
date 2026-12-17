// RUN: --deadlock-check
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: Thread 0 blocked in pthread_mutex_lock
#include <pthread.h>

pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;

int main(void) {
  pthread_mutex_lock(&m);
  pthread_mutex_lock(&m);
}
