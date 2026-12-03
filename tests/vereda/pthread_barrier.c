// Without threads a barrier of count 1 lets its one waiter through as the
// serial thread, and a barrier of a larger count never completes; each
// barrier keeps its own count, and a count of 0 is refused (#755).
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <errno.h>
#include <pthread.h>

extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assert(int);

int main(void) {
  pthread_barrier_t one, two, none;
  __VERIFIER_assert(pthread_barrier_init(&one, NULL, 1) == 0);
  __VERIFIER_assert(pthread_barrier_init(&two, NULL, 2) == 0);
  __VERIFIER_assert(pthread_barrier_init(&none, NULL, 0) == EINVAL);
  __VERIFIER_assert(pthread_barrier_wait(&one) == PTHREAD_BARRIER_SERIAL_THREAD);
  __VERIFIER_assert(pthread_barrier_wait(&one) == PTHREAD_BARRIER_SERIAL_THREAD);
  if (__VERIFIER_nondet_int()) {
    pthread_barrier_wait(&two);
    __VERIFIER_assert(0);
  }
  __VERIFIER_assert(pthread_barrier_destroy(&one) == 0);
  __VERIFIER_assert(pthread_barrier_destroy(&two) == 0);
  return 0;
}
