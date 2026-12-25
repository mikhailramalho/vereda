// C11 threads (7.26) on the POSIX calls the walker knows. ir inlines these
// bodies into the program before it looks for threads (mapC11Threads), so
// every later stage sees the pthread calls alone.
#include <errno.h>
#include <limits.h>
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

// The C11 result for an errno value. ir puts selects in its place: branches
// would stay in the program where the result is unused, and hide the shape of
// a wait loop.
int __vereda_c11_result(int error);
#define result __vereda_c11_result

// thrd_create, mtx_init and cnd_init may fail for want of resources, with the
// values C11 names for each. A failed call does nothing else, so what it was to
// set up stays unset. The POSIX call itself then succeeds.
int thrd_create(thrd_t *thread, thrd_start_t start, void *arg) {
  int failure = __VERIFIER_nondet_int();
  if (failure == thrd_nomem || failure == thrd_error)
    return failure;
  pthread_create(thread, 0, __vereda_c11_start(start), arg);
  return thrd_success;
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
  if (__VERIFIER_nondet_int())
    return thrd_error;
  pthread_mutex_t *m = (pthread_mutex_t *)mutex;
  if (!(type & mtx_recursive)) {
    pthread_mutex_init(m, 0);
    return thrd_success;
  }
  pthread_mutexattr_t attr;
  pthread_mutexattr_init(&attr);
  pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_RECURSIVE);
  pthread_mutex_init(m, &attr);
  pthread_mutexattr_destroy(&attr);
  return thrd_success;
}
int mtx_lock(mtx_t *mutex) { return result(pthread_mutex_lock((pthread_mutex_t *)mutex)); }
int mtx_trylock(mtx_t *mutex) { return result(pthread_mutex_trylock((pthread_mutex_t *)mutex)); }
// Only a mutex that is not free at once can time out. A second attempt stands
// for the moment the wait ends with the mutex, so the wait never blocks.
int mtx_timedlock(mtx_t *mutex, const struct timespec *deadline) {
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

int cnd_init(cnd_t *cond) {
  int failure = __VERIFIER_nondet_int();
  if (failure == thrd_nomem || failure == thrd_error)
    return failure;
  pthread_cond_init((pthread_cond_t *)cond, 0);
  return thrd_success;
}
int cnd_wait(cnd_t *cond, mtx_t *mutex) {
  return result(pthread_cond_wait((pthread_cond_t *)cond, (pthread_mutex_t *)mutex));
}
int cnd_timedwait(cnd_t *cond, mtx_t *mutex,
                  const struct timespec *deadline) {
  return result(pthread_cond_timedwait((pthread_cond_t *)cond, (pthread_mutex_t *)mutex, deadline));
}
int cnd_signal(cnd_t *cond) { return result(pthread_cond_signal((pthread_cond_t *)cond)); }
int cnd_broadcast(cnd_t *cond) { return result(pthread_cond_broadcast((pthread_cond_t *)cond)); }
void cnd_destroy(cnd_t *cond) { pthread_cond_destroy((pthread_cond_t *)cond); }

void call_once(once_flag *flag, void (*init)(void)) { pthread_once((pthread_once_t *)flag, init); }

// The walker's key state belongs to the threaded walk. With one thread, main,
// whose return runs no destructor, the values are ordinary memory. As in the
// walk, a new key is any number that no live key has, so a deleted key's
// number can come back.
static void *values[PTHREAD_KEYS_MAX];
static _Bool live[PTHREAD_KEYS_MAX];
static unsigned keys;
int tss_create(tss_t *key, tss_dtor_t destructor) {
  if (__vereda_threaded())
    return result(pthread_key_create(key, destructor));
  if (keys == PTHREAD_KEYS_MAX)
    return thrd_error;
  tss_t id = __VERIFIER_nondet_uint();
  __VERIFIER_assume(id < PTHREAD_KEYS_MAX && !live[id]);
  live[id] = 1;
  values[id] = 0;
  keys++;
  *key = id;
  return thrd_success;
}
void *tss_get(tss_t key) {
  if (__vereda_threaded())
    return pthread_getspecific(key);
  return key < PTHREAD_KEYS_MAX && live[key] ? values[key] : 0;
}
int tss_set(tss_t key, void *value) {
  if (__vereda_threaded())
    return result(pthread_setspecific(key, value));
  if (key >= PTHREAD_KEYS_MAX || !live[key])
    return thrd_error;
  values[key] = value;
  return thrd_success;
}
void tss_delete(tss_t key) {
  if (__vereda_threaded())
    pthread_key_delete(key);
  else if (key < PTHREAD_KEYS_MAX && live[key]) {
    live[key] = 0;
    keys--;
  }
}
