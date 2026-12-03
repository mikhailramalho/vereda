// Models of pthread_once and the barrier functions for a program without
// threads (pthread_create is refused), after POSIX.1-2024. A pthread_once_t,
// which PTHREAD_ONCE_INIT zeroes, is set when its routine first runs. A
// barrier keeps its count in the object, and with one thread its wait
// completes only when the count is 1.
#include <errno.h>
#include <pthread.h>

void __VERIFIER_assume(int);

int pthread_once(pthread_once_t *once, void (*init)(void)) {
  if (*once == 0) {
    *once = 1;
    init();
  }
  return 0;
}

int pthread_barrier_init(pthread_barrier_t *barrier,
                         const pthread_barrierattr_t *attr, unsigned count) {
  if (count == 0)
    return EINVAL;
  barrier->__align = count;
  return 0;
}

int pthread_barrier_wait(pthread_barrier_t *barrier) {
  // No other thread can arrive, so a count above 1 ends the path; under
  // termination that would hide a program blocked here forever.
  __VERIFIER_assume(barrier->__align == 1);
  return PTHREAD_BARRIER_SERIAL_THREAD;
}

int pthread_barrier_destroy(pthread_barrier_t *barrier) { return 0; }
