// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN
// NATIVE: UNDEFINED
// Main calling pthread_exit while holding the verifier lock leaves workers blocked.
#include <pthread.h>
#include "../concurrency_native.h"
void *worker(void *p) {
  reach_error();
  return 0;
}
int main(void) {
  pthread_t t;
  __VERIFIER_atomic_begin();
  pthread_create(&t, 0, worker, 0);
  pthread_exit(0);
}
