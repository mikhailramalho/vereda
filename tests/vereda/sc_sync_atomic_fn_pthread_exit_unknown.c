// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN
// NATIVE: UNDEFINED
// A verifier atomic function calling pthread_exit leaves the verifier lock held.
#include <pthread.h>
#include "../concurrency_native.h"
int x = 0;
void __VERIFIER_atomic_work(void) {
  x = 1;
  pthread_exit(0);
}
void *worker(void *p) {
  __VERIFIER_atomic_work();
  return 0;
}
int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
  if (x == 1) reach_error();
  return 0;
}
