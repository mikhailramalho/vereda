// C11 threads (7.26) on the POSIX calls the walker knows. ir inlines these
// bodies into the program before it looks for threads (mapC11Threads), so
// every later stage sees the pthread calls alone.
#include <errno.h>
#include <pthread.h>
#include <threads.h>
#include <time.h>

void __VERIFIER_assume(int);
int __VERIFIER_nondet_int(void);
long __VERIFIER_nondet_long(void);
unsigned __VERIFIER_nondet_uint(void);
int __vereda_threaded(void);
int __vereda_sync_cond_timeout(const struct timespec *);
// ir replaces this by a copy of the function that returns its int as a
// pointer, as pthread_create expects.
void *(*__vereda_c11_start(thrd_start_t))(void *);

__attribute__((always_inline)) static inline int result(int error) {
  return error == 0           ? thrd_success
         : error == EBUSY     ? thrd_busy
         : error == ENOMEM    ? thrd_nomem
         : error == ETIMEDOUT ? thrd_timedout
                              : thrd_error;
}

int thrd_create(thrd_t *thread, thrd_start_t start, void *arg) {
  return result(pthread_create(thread, 0, __vereda_c11_start(start), arg));
}
int thrd_join(thrd_t thread, int *res) {
  if (!res)
    return result(pthread_join(thread, 0));
  void *value;
  int error = pthread_join(thread, &value);
  *res = (int)(long)value;
  return result(error);
}
void thrd_exit(int res) { pthread_exit((void *)(long)res); }
int thrd_detach(thrd_t thread) { return result(pthread_detach(thread)); }
thrd_t thrd_current(void) { return pthread_self(); }
#undef thrd_equal
int thrd_equal(thrd_t a, thrd_t b) { return a == b; }
// Every interleaving is explored without a yield.
void thrd_yield(void) {}
int thrd_sleep(const struct timespec *duration, struct timespec *remaining) {
  time_t s = duration->tv_sec;
  long ns = duration->tv_nsec;
  if (s < 0 || ns < 0 || ns > 999999999)
    return -2;
  if (!__VERIFIER_nondet_int())
    return 0;
  // A signal ended the sleep.
  if (remaining) {
    long rs = __VERIFIER_nondet_long(), rns = __VERIFIER_nondet_long();
    __VERIFIER_assume(rs >= 0 && rns >= 0 && rns <= 999999999 &&
                      (rs < s || (rs == s && rns <= ns)));
    remaining->tv_sec = rs;
    remaining->tv_nsec = rns;
  }
  return -1;
}

int mtx_init(mtx_t *mutex, int type) {
  pthread_mutex_t *m = (pthread_mutex_t *)mutex;
  if (!(type & mtx_recursive))
    return result(pthread_mutex_init(m, 0));
  pthread_mutexattr_t attr;
  pthread_mutexattr_init(&attr);
  pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_RECURSIVE);
  int error = pthread_mutex_init(m, &attr);
  pthread_mutexattr_destroy(&attr);
  return result(error);
}
int mtx_lock(mtx_t *mutex) { return result(pthread_mutex_lock((pthread_mutex_t *)mutex)); }
int mtx_trylock(mtx_t *mutex) { return result(pthread_mutex_trylock((pthread_mutex_t *)mutex)); }
// Only a mutex that is not free at once can time out. A second attempt stands
// for the moment the wait ends with the mutex, so the wait never blocks.
int mtx_timedlock(mtx_t *restrict mutex, const struct timespec *restrict deadline) {
  int error = pthread_mutex_trylock((pthread_mutex_t *)mutex);
  if (error == EBUSY) {
    __vereda_sync_cond_timeout(deadline);
    if (__VERIFIER_nondet_int())
      return thrd_timedout;
    error = pthread_mutex_trylock((pthread_mutex_t *)mutex);
    __VERIFIER_assume(error == 0);
  }
  return result(error);
}
int mtx_unlock(mtx_t *mutex) { return result(pthread_mutex_unlock((pthread_mutex_t *)mutex)); }
void mtx_destroy(mtx_t *mutex) { pthread_mutex_destroy((pthread_mutex_t *)mutex); }

int cnd_init(cnd_t *cond) { return result(pthread_cond_init((pthread_cond_t *)cond, 0)); }
int cnd_wait(cnd_t *cond, mtx_t *mutex) {
  return result(pthread_cond_wait((pthread_cond_t *)cond, (pthread_mutex_t *)mutex));
}
int cnd_timedwait(cnd_t *restrict cond, mtx_t *restrict mutex,
                  const struct timespec *restrict deadline) {
  return result(pthread_cond_timedwait((pthread_cond_t *)cond, (pthread_mutex_t *)mutex, deadline));
}
int cnd_signal(cnd_t *cond) { return result(pthread_cond_signal((pthread_cond_t *)cond)); }
int cnd_broadcast(cnd_t *cond) { return result(pthread_cond_broadcast((pthread_cond_t *)cond)); }
void cnd_destroy(cnd_t *cond) { pthread_cond_destroy((pthread_cond_t *)cond); }

void call_once(once_flag *flag, void (*init)(void)) { pthread_once((pthread_once_t *)flag, init); }

// The walker's key state belongs to the threaded walk. With one thread, main,
// whose return runs no destructor, the values are ordinary memory. The first
// key's number is not fixed.
static void *values[1024];
static tss_t first_key, keys;
int tss_create(tss_t *key, tss_dtor_t destructor) {
  if (__vereda_threaded())
    return result(pthread_key_create(key, destructor));
  if (keys == 1024)
    return thrd_error;
  if (keys == 0) {
    first_key = __VERIFIER_nondet_uint();
    __VERIFIER_assume(first_key < 1024);
  }
  *key = first_key + keys++;
  return thrd_success;
}
void *tss_get(tss_t key) {
  if (__vereda_threaded())
    return pthread_getspecific(key);
  return key - first_key < keys ? values[key - first_key] : 0;
}
int tss_set(tss_t key, void *value) {
  if (__vereda_threaded())
    return result(pthread_setspecific(key, value));
  if (key - first_key >= keys)
    return thrd_error;
  values[key - first_key] = value;
  return thrd_success;
}
void tss_delete(tss_t key) {
  if (__vereda_threaded())
    pthread_key_delete(key);
}
