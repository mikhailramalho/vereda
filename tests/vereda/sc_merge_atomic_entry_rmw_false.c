// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// Atomic worker entries created under a branch in a loop perform seq_cst RMWs.
// Native replay finishes each real child before create returns.
#include <pthread.h>
#include "../concurrency_native.h"
#include <stdatomic.h>
_Atomic int x;
static void *__VERIFIER_atomic_worker(void *arg) {
  for (int i = 0; i < 2; ++i) atomic_fetch_add(&x, 1);
  return 0;
}
int main(void) {
  pthread_t handles[2];
  if (__VERIFIER_nondet_int()) {
    for (int i = 0; i < 2; ++i)
      pthread_create(&handles[i], 0, __VERIFIER_atomic_worker, 0);
    for (int i = 0; i < 2; ++i) pthread_join(handles[i], 0);
    if (atomic_load(&x) == 4) reach_error();
  }
  return 0;
}
