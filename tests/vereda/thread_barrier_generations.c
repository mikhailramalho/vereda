// RUN: -m32 --property unreach-call
// RUN: -m64 --property unreach-call
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);

static pthread_barrier_t barrier;
static int first, second;

static int serial(void) {
  return pthread_barrier_wait(&barrier) == PTHREAD_BARRIER_SERIAL_THREAD;
}

static void *worker(void *unused) {
  first = serial();
  second = serial();
  return 0;
}

int main(void) {
  unsigned count = __VERIFIER_nondet_uint();
  if (count < 1 || count > 2) return 0;
  pthread_barrier_init(&barrier, 0, count);
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  int a = serial();
  int b = serial();
  pthread_join(t, 0);
  pthread_barrier_destroy(&barrier);
  // With one participant every arrival is its own generation.
  if (first + a != 3 - count || second + b != 3 - count) reach_error();
}
