// NATIVE: BLOCK
// RUN: -m32 --deadlock-check
// RUN: -m64 --deadlock-check
// RUN: -m32 --termination --prune-const-writes
// RUN: -m64 --termination --prune-const-writes
// EXPECT: ^VERIFICATION FAILED$
#include <pthread.h>
pthread_mutex_t m;
int main(void) {
  pthread_mutexattr_t a;
  pthread_mutexattr_init(&a);
  pthread_mutexattr_settype(&a, PTHREAD_MUTEX_NORMAL);
  pthread_mutex_init(&m, &a);
  pthread_mutexattr_destroy(&a);
  pthread_mutex_lock(&m);
  pthread_mutex_lock(&m);
  return 0;
}
