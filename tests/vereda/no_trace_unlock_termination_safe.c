// RUN: -m32 --property=termination --unwind 1
// RUN: -m64 --property=termination --unwind 1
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
