// NATIVE: BLOCK
// RUN: -m32 --termination --prune-const-writes
// RUN: -m64 --termination --prune-const-writes
// EXPECT: ^VERIFICATION FAILED$
#include <pthread.h>
pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t c = PTHREAD_COND_INITIALIZER;
int main(void) {
  pthread_mutex_lock(&m);
  pthread_cond_wait(&c, &m);
  pthread_mutex_unlock(&m);
  return 0;
}
