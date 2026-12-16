// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// A worker creates and joins a mutex worker whose helper terminates with a result.
// Native replay finishes each real child before create returns.
#include <pthread.h>
#include "../concurrency_native.h"
int x;
pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;
static void stop(void *arg) {
  pthread_mutex_lock(&m);
  x = x + 1;
  pthread_mutex_unlock(&m);
  pthread_exit(arg);
}
static void *child(void *arg) { stop(arg); reach_error(); return 0; }
static void *worker(void *arg) {
  for (int i = 0; i < 2; ++i) {
    pthread_t handle;
    void *result = 0;
    pthread_create(&handle, 0, child, &x);
    pthread_join(handle, &result);
    if (result != &x) reach_error();
  }
  return 0;
}
int main(void) {
  pthread_t handle;
  pthread_create(&handle, 0, worker, 0);
  pthread_join(handle, 0);
  if (x == 2) reach_error();
  return 0;
}
