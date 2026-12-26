// POSIX synchronization wrappers. Threaded state transitions use the walker's
// SC ledger. The sequential once/barrier branches retain their byte models;
// with one thread a barrier wait completes only when its count is one.
#include <errno.h>
#include <limits.h>
#include <pthread.h>

void __VERIFIER_assume(int);
int __VERIFIER_nondet_int(void);
int __vereda_threaded(void);
int __vereda_sync_once_enter(pthread_once_t *);
int __vereda_sync_once_done(pthread_once_t *);
int __vereda_sync_barrier_init(pthread_barrier_t *, const pthread_barrierattr_t *, unsigned);
unsigned long long __vereda_sync_barrier_arrive(pthread_barrier_t *);
int __vereda_sync_barrier_resume(pthread_barrier_t *, unsigned long long);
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
    unsigned long long ticket = __vereda_sync_barrier_arrive(barrier);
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

// Keys of a program with one thread that never calls pthread_exit: ir links
// these only then (linkModels), and the walker keeps the keys of any other.
// Neither a return from main nor exit runs a destructor. As in glibc, the
// lowest free number is taken, and a value for a key from 32 on may need
// memory for the block of 32 keys around it. A word holds the live keys of a
// block, so that a search passes a full block in one step.
static unsigned used[PTHREAD_KEYS_MAX / 32];
static _Bool blocks[PTHREAD_KEYS_MAX / 32];
static void *values[PTHREAD_KEYS_MAX];

static _Bool live(pthread_key_t key) {
  return key < PTHREAD_KEYS_MAX && used[key / 32] >> key % 32 & 1;
}
int pthread_key_create(pthread_key_t *key, void (*destructor)(void *)) {
  for (unsigned block = 0; block < PTHREAD_KEYS_MAX / 32; ++block)
    if (~used[block])
      for (unsigned bit = 0; bit < 32; ++bit)
        if (!(used[block] >> bit & 1)) {
          used[block] |= 1u << bit;
          *key = block * 32 + bit;
          values[*key] = 0;
          return 0;
        }
  return EAGAIN;
}
int pthread_key_delete(pthread_key_t key) {
  if (!live(key))
    return EINVAL;
  used[key / 32] &= ~(1u << key % 32);
  return 0;
}
void *pthread_getspecific(pthread_key_t key) { return live(key) ? values[key] : 0; }
int pthread_setspecific(pthread_key_t key, const void *value) {
  if (!live(key))
    return EINVAL;
  if (key >= 32 && value && !blocks[key / 32]) {
    if (__VERIFIER_nondet_int())
      return ENOMEM;
    blocks[key / 32] = 1;
  }
  values[key] = (void *)value;
  return 0;
}
