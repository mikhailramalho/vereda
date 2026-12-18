#include "sc_posix_review.h"

static pthread_mutex_t m;
static pthread_cond_t c;
static int a, b;

#ifdef VEREDA_NATIVE
// Hold the waiter in its critical section for each busy probe. The
// successful probe signals the waiter before releasing the mutex.
static sem_t held, proceed;
static int signals;
static void busy_probe(void) {
  sem_post(&held);
  sem_wait(&proceed);
}
#endif

#ifdef TIMED_HELPER
static void wait_once(void) {
  struct timespec deadline;
  deadline.tv_sec = 2000000000;
  deadline.tv_nsec = 0;
  int r = pthread_cond_timedwait(&c, &m, &deadline);
  A(r == 0 || r == ETIMEDOUT);
}
#endif

static void *waiter(void *arg) {
  pthread_mutex_lock(&m);
#ifdef TIMED_HELPER
  while (!a) {
#else
  while (!a || !b) {
#endif
#ifdef VEREDA_NATIVE
    if (signals == 2)
      break;
    busy_probe();
    int before = signals;
    do {
#endif
#ifdef TIMED_HELPER
      wait_once();
#else
      pthread_cond_wait(&c, &m);
#endif
#ifdef VEREDA_NATIVE
    } while (before == signals);
#endif
  }
  pthread_mutex_unlock(&m);
  return 0;
}

static int probe(pthread_mutex_t *lock) {
  int r = pthread_mutex_trylock(lock);
  if (r == 0) {
#ifdef VEREDA_NATIVE
    ++signals;
#endif
    pthread_cond_signal(&c);
    pthread_mutex_unlock(lock);
  }
  return r;
}

static void observe(int *first, int *second) {
#ifdef VEREDA_NATIVE
  sem_wait(&held);
#endif
  *first = probe(&m);
#ifdef VEREDA_NATIVE
  sem_post(&proceed);
  pthread_mutex_lock(&m);
  pthread_mutex_unlock(&m);
#endif
  *second = probe(&m);
}

int main(void) {
  pthread_t t;
  int r1, r2, r3, r4;
  pthread_mutex_init(&m, 0);
  pthread_cond_init(&c, 0);
#ifdef VEREDA_NATIVE
  sem_init(&held, 0, 0);
  sem_init(&proceed, 0, 0);
#endif
  pthread_create(&t, 0, waiter, 0);
  observe(&r1, &r2);
  observe(&r3, &r4);
  if (r1 != 0 && r2 == 0 && r3 != 0 && r4 == 0)
    A(r1 == EXPECTED_BUSY && r3 == EXPECTED_BUSY);
#ifdef VEREDA_NATIVE
  pthread_join(t, 0);
#endif
  return 0;
}
