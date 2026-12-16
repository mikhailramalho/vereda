// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: VERIFICATION FAILED
// Workers joined in a loop contain nested atomic regions and return a global pointer.
// Native replay finishes each real child before create returns.
#include <pthread.h>
#include "../concurrency_native.h"
int x;
static void *worker(void *arg) {
  {
    __VERIFIER_atomic_begin();
    __VERIFIER_atomic_begin();
    x = x + 1;
    __VERIFIER_atomic_end();
    __VERIFIER_atomic_end();
  }
  return &x;
}
int main(void) {
  pthread_t handle;
  for (int i = 0; i < 2; ++i) {
    void *result = 0;
    pthread_create(&handle, 0, worker, 0);
    pthread_join(handle, &result);
    if (result != &x) reach_error();
  }
  if (x != 2) reach_error();
  return 0;
}
