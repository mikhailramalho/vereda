// RUN: -m32 --property=termination --unwind 1
// RUN: -m64 --property=termination --unwind 1
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: single thread may remain blocked in pthread_cond_wait
#include <pthread.h>

pthread_mutex_t m;
pthread_cond_t cond;
volatile int x;

int main(void) {
  pthread_mutex_init(&m, 0);
  pthread_cond_init(&cond, 0);
  pthread_mutex_lock(&m);
  while (!x) {
    pthread_cond_wait(&cond, &m);
  }
  pthread_mutex_unlock(&m);
  return 0;
}
