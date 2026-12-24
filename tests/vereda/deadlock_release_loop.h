// The main thread owns m throughout a finite loop. A prefix cut before
// the unlock does not establish that the worker is permanently blocked.
#include <pthread.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);

pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;

void *worker(void *arg) {
  pthread_mutex_lock(&m);
  pthread_mutex_unlock(&m);
  return 0;
}

int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  __VERIFIER_assume(n > 0 && n <= 3);
  pthread_mutex_lock(&m);
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  volatile unsigned i = 0;
  while (i < n)
    ++i;
  pthread_mutex_unlock(&m);
  pthread_join(t, 0);
}
