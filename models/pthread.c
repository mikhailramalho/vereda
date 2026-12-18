// POSIX synchronization wrappers. Threaded state transitions use the walker's
// SC ledger. The sequential once/barrier branches retain their byte models;
// with one thread a barrier wait completes only when its count is one.
#include <errno.h>
#include <pthread.h>

void __VERIFIER_assume(int);
int __vereda_threaded(void);
int __vereda_sync_once_enter(pthread_once_t *);
int __vereda_sync_once_done(pthread_once_t *);
int __vereda_sync_barrier_init(pthread_barrier_t *, const pthread_barrierattr_t *, unsigned);
int __vereda_sync_barrier_arrive(pthread_barrier_t *);
int __vereda_sync_barrier_resume(pthread_barrier_t *, int);
int __vereda_sync_barrier_destroy(pthread_barrier_t *);
void __vereda_sync_barrier_block(void);
int __vereda_sync_cond_check(pthread_cond_t *, pthread_mutex_t *);
int __vereda_sync_cond_resume(pthread_cond_t *, int);
int __vereda_sync_cond_timeout(const struct timespec *);

// Carry the target C ABI's opaque extent through pointer loads and helpers.
int __vereda_mutex_init(pthread_mutex_t *, const pthread_mutexattr_t *,
                        unsigned long, unsigned long);
int pthread_mutex_init(pthread_mutex_t *mutex, const pthread_mutexattr_t *attr) {
  return __vereda_mutex_init(mutex, attr, sizeof(*mutex), _Alignof(pthread_mutex_t));
}

int pthread_cond_wait(pthread_cond_t *cond, pthread_mutex_t *mutex) {
  int ticket = __vereda_sync_cond_check(cond, mutex);
  pthread_mutex_unlock(mutex);
  // A spurious wakeup may occur at any time; an uncompleted reacquisition
  // retains the released-mutex prefix.
  pthread_mutex_lock(mutex);
  __vereda_sync_cond_resume(cond, ticket);
  return 0;
}
int pthread_cond_timedwait(pthread_cond_t *cond, pthread_mutex_t *mutex,
                           const struct timespec *deadline) {
  __vereda_sync_cond_timeout(deadline);
  pthread_cond_wait(cond, mutex);
  extern int __VERIFIER_nondet_int(void);
  return __VERIFIER_nondet_int() ? ETIMEDOUT : 0;
}

int pthread_once(pthread_once_t *once, void (*init)(void)) {
  if (__vereda_threaded()) {
    if (__vereda_sync_once_enter(once)) {
      init();
      __vereda_sync_once_done(once);
    }
    return 0;
  }
  if (*once == 0) {
    *once = 1;
    init();
  }
  return 0;
}

int pthread_barrier_init(pthread_barrier_t *barrier,
                         const pthread_barrierattr_t *attr, unsigned count) {
  if (__vereda_threaded())
    return __vereda_sync_barrier_init(barrier, attr, count);
  if (count == 0)
    return EINVAL;
  barrier->__align = count;
  return 0;
}

int pthread_barrier_wait(pthread_barrier_t *barrier) {
  if (__vereda_threaded()) {
    int ticket = __vereda_sync_barrier_arrive(barrier);
    return __vereda_sync_barrier_resume(barrier, ticket);
  }
  // No other thread can arrive. Retain the blocked execution for termination
  // before excluding it from paths that can reach later program statements.
  if (barrier->__align > 1)
    __vereda_sync_barrier_block();
  __VERIFIER_assume(barrier->__align == 1);
  return PTHREAD_BARRIER_SERIAL_THREAD;
}

int pthread_barrier_destroy(pthread_barrier_t *barrier) {
  if (__vereda_threaded())
    return __vereda_sync_barrier_destroy(barrier);
  return 0;
}
