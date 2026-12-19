// RUN: --property-file %S/properties/unreach-call.prp
// RUN: --property-file %S/properties/no-data-race.prp
// EXPECT: ^VERIFICATION UNKNOWN
// NATIVE: UNDEFINED
// A worker calling pthread_exit without releasing the verifier lock is outside admission.
#include <pthread.h>
#include "../concurrency_native.h"
int x = 0;
void *worker(void *p) {
  __VERIFIER_atomic_begin();
  x = 1;
  pthread_exit(0);
}
int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
  if (x == 1) reach_error();
  return 0;
}
