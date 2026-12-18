// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <errno.h>
#include <pthread.h>
#include "../concurrency_native.h"

pthread_mutex_t m;
pthread_cond_t cond = PTHREAD_COND_INITIALIZER;

static void *probe(void *arg) {
  int rc = pthread_mutex_trylock(&m);
  if (!rc) pthread_mutex_unlock(&m);
  if (rc != (arg ? EBUSY : 0)) reach_error();
  return 0;
}

int main(void) {
  pthread_mutexattr_t a;
  pthread_t t;
  if (pthread_mutexattr_init(&a) ||
      pthread_mutexattr_settype(&a, PTHREAD_MUTEX_RECURSIVE) ||
      pthread_mutex_init(&m, &a) ||
      pthread_mutexattr_settype(&a, PTHREAD_MUTEX_NORMAL) ||
      pthread_mutexattr_destroy(&a)) reach_error();
  pthread_mutex_lock(&m);
  pthread_mutex_lock(&m);
  if (pthread_mutex_trylock(&m)) reach_error();
  struct timespec deadline;
  deadline.tv_sec = deadline.tv_nsec = 0;
  int rc = pthread_cond_timedwait(&cond, &m, &deadline);
  if (rc != 0 && rc != ETIMEDOUT) reach_error();
  pthread_mutex_unlock(&m);
  pthread_mutex_unlock(&m);
  pthread_create(&t, 0, probe, &m);
  pthread_join(t, 0);
  pthread_mutex_unlock(&m);
  pthread_create(&t, 0, probe, 0);
  pthread_join(t, 0);
  pthread_mutex_destroy(&m);
}
