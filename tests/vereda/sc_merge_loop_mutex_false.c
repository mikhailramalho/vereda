// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// Loop creates fill a handle array; every worker increment holds the same mutex.
// Native replay finishes each real child before create returns.
#include <pthread.h>
#include "../concurrency_native.h"
int x;
pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;
static void *worker(void *arg) {
  pthread_mutex_lock(&m);
  x = x + 1;
  pthread_mutex_unlock(&m);
  return 0;
}
int main(void) {
  pthread_t handles[3];
  for (int i = 0; i < 3; ++i) pthread_create(&handles[i], 0, worker, 0);
  for (int i = 0; i < 3; ++i) pthread_join(handles[i], 0);
  if (x == 3) reach_error();
  return 0;
}
