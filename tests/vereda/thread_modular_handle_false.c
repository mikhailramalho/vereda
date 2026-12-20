// RUN: --k-induction --property-file %S/properties/no-overflow.prp
// EXPECT: ^VERIFICATION (FAILED|UNKNOWN)
// EXPECT-NOT: VERIFICATION SUCCESSFUL
#include <pthread.h>
#include <limits.h>
static pthread_t handle;
static pthread_mutex_t ready = PTHREAD_MUTEX_INITIALIZER;
static void *worker(void *arg) {
  pthread_mutex_lock(&ready);
  if (handle != 0) {
    volatile int value = INT_MAX;
    value = value + 1;
  }
  pthread_mutex_unlock(&ready);
  return 0;
}
int main(void) {
  pthread_mutex_lock(&ready);
  pthread_create(&handle, 0, worker, 0);
  pthread_mutex_unlock(&ready);
  pthread_join(handle, 0);
  return 0;
}
