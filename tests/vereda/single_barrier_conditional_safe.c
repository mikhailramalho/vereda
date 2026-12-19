// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>
#include "../concurrency_native.h"

pthread_barrier_t barrier;
int main(void) {
  pthread_barrier_init(&barrier, 0, 2);
  // Attribute operations cannot change the already initialized barrier.
  pthread_barrierattr_t attr;
  pthread_barrierattr_init(&attr);
  pthread_barrierattr_setpshared(&attr, PTHREAD_PROCESS_SHARED);
  int mode;
  pthread_barrierattr_getpshared(&attr, &mode);
  pthread_barrierattr_destroy(&attr);
  if (!__VERIFIER_nondet_int()) {
    pthread_barrier_wait(&barrier);
    reach_error();
  }
  return 0;
}
