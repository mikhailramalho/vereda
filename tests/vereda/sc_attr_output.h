#include <pthread.h>
#include "../concurrency_native.h"
static pthread_mutexattr_t attr;
static int type[2], idx;
static pthread_t h;
static void *worker(void *arg) {
  if ((type[idx] == PTHREAD_MUTEX_ERRORCHECK && type[1 - idx] == 0) == EXPECT_BAD)
    reach_error();
  return 0;
}
int main(void) {
  idx = __VERIFIER_nondet_int() & 1;
  pthread_mutexattr_init(&attr);
  pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_ERRORCHECK);
  pthread_mutexattr_gettype(&attr, &type[idx]);
  pthread_create(&h, 0, worker, 0);
  pthread_join(h, 0);
  pthread_mutexattr_destroy(&attr);
}
