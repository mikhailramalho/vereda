// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <errno.h>
#include <pthread.h>
#include "../concurrency_native.h"

pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;
int main(void) {
  pthread_barrierattr_t b;
  pthread_condattr_t c;
  pthread_mutex_lock(&m);
  pthread_barrierattr_init(&b);
  pthread_barrierattr_setpshared(&b, PTHREAD_PROCESS_SHARED);
  pthread_condattr_init(&c);
  pthread_condattr_setclock(&c, CLOCK_MONOTONIC);
  pthread_condattr_destroy(&c);
  pthread_barrierattr_destroy(&b);
  if (pthread_mutex_trylock(&m) != EBUSY)
    reach_error();
  pthread_mutex_unlock(&m);
  return 0;
}
