// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction
// EXPECT: ^VERIFICATION FAILED$
#include <pthread.h>
#include <sys/mman.h>
#include <unistd.h>
#include "../concurrency_native.h"

pthread_barrier_t *barrier;
int main(void) {
  int wait = __VERIFIER_nondet_int();
  barrier = mmap(0, sizeof(*barrier), PROT_READ | PROT_WRITE,
                 MAP_SHARED | MAP_ANONYMOUS, -1, 0);
  pthread_barrierattr_t attr;
  if (barrier == MAP_FAILED || pthread_barrierattr_init(&attr))
    return 1;
  pthread_barrierattr_setpshared(&attr, PTHREAD_PROCESS_SHARED);
  pthread_barrier_init(barrier, &attr, 2);
  fork();
  if (wait) {
    pthread_barrier_wait(barrier);
    reach_error();
  }
  return 0;
}
