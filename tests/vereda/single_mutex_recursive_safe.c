// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <errno.h>
#include <pthread.h>
#include "../concurrency_native.h"
pthread_mutex_t m;
int main(void) {
  pthread_mutexattr_t a;
  pthread_mutexattr_init(&a);
  pthread_mutexattr_settype(&a, PTHREAD_MUTEX_RECURSIVE);
  int kind;
  if (pthread_mutexattr_gettype(&a, &kind) || kind != PTHREAD_MUTEX_RECURSIVE) reach_error();
  pthread_mutex_init(&m, &a);
  pthread_mutexattr_destroy(&a);
  if (pthread_mutex_lock(&m)) reach_error();
  if (pthread_mutex_lock(&m)) reach_error();
  if (pthread_mutex_trylock(&m)) reach_error();
  if (pthread_mutex_unlock(&m)) reach_error();
  if (pthread_mutex_unlock(&m)) reach_error();
  if (pthread_mutex_unlock(&m)) reach_error();
  if (pthread_mutex_unlock(&m) != EPERM) reach_error();
  return 0;
}
