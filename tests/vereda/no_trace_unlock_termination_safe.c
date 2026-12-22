// RUN: -m32 --unwind 1 --termination --prune-const-writes
// RUN: -m64 --unwind 1 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>

pthread_mutex_t m;
volatile int x;

int main(void) {
  pthread_mutex_init(&m, 0);
  pthread_mutex_lock(&m);
  x = 1;
  while (!x) {
    pthread_mutex_unlock(&m);
    pthread_mutex_lock(&m);
  }
  pthread_mutex_unlock(&m);
  return 0;
}
