// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <errno.h>
#include <pthread.h>
#include "../concurrency_native.h"

pthread_mutex_t m;

static void *probe(void *arg) {
  if (pthread_mutex_unlock(&m) != EPERM) reach_error();
  if (pthread_mutex_trylock(&m) != EBUSY) reach_error();
  return 0;
}

int main(void) {
  pthread_mutexattr_t a;
  pthread_t t;
  pthread_mutexattr_init(&a);
  pthread_mutexattr_settype(&a, PTHREAD_MUTEX_ERRORCHECK);
  int kind;
  if (pthread_mutexattr_gettype(&a, &kind) || kind != PTHREAD_MUTEX_ERRORCHECK) reach_error();
  pthread_mutex_init(&m, &a);
  pthread_mutexattr_destroy(&a);
  pthread_mutex_lock(&m);
  pthread_create(&t, 0, probe, 0);
  pthread_join(t, 0);
  if (pthread_mutex_trylock(&m) != EBUSY) reach_error();
  if (pthread_mutex_lock(&m) != EDEADLK) reach_error();
  pthread_mutex_unlock(&m);
  pthread_mutex_destroy(&m);
}
