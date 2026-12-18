// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN
// NATIVE: UNDEFINED
// A helper calling pthread_exit inside a caller's atomic region leaves the lock held.
#include <pthread.h>
#include "../concurrency_native.h"
int x = 0;
static void stop_thread(void) { pthread_exit(0); }
void *worker(void *p) {
  __VERIFIER_atomic_begin();
  x = 1;
  stop_thread();
  __VERIFIER_atomic_end();
  return 0;
}
int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
  if (x == 1) reach_error();
  return 0;
}
