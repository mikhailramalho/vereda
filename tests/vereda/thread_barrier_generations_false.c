// RUN: -m32 --property unreach-call
// RUN: -m64 --property unreach-call
// EXPECT: ^VERIFICATION FAILED$
#include <pthread.h>
extern void reach_error(void);
static pthread_barrier_t barrier;

static void *worker(void *unused) {
  pthread_barrier_wait(&barrier);
  pthread_barrier_wait(&barrier);
  return 0;
}

int main(void) {
  pthread_barrier_init(&barrier, 0, 2);
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  int a = pthread_barrier_wait(&barrier);
  int b = pthread_barrier_wait(&barrier);
  pthread_join(t, 0);
  // A new generation may name a different serial thread.
  if (a == PTHREAD_BARRIER_SERIAL_THREAD && b == 0) reach_error();
}
