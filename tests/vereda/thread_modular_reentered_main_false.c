// RUN: --k-induction --property-file %S/properties/no-overflow.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
#include <pthread.h>
#include <limits.h>
static int entered;
static int shared;
static pthread_mutex_t ready = PTHREAD_MUTEX_INITIALIZER;
static void *worker(void *arg) {
  pthread_mutex_lock(&ready);
  volatile int result = shared + 1;
  pthread_mutex_unlock(&ready);
  return 0;
}
int main(void) {
  if (entered) {
    shared = INT_MAX;
    return 0;
  }
  entered = 1;
  pthread_t t;
  pthread_mutex_lock(&ready);
  pthread_create(&t, 0, worker, 0);
  main();
  pthread_mutex_unlock(&ready);
  pthread_join(t, 0);
  return 0;
}
