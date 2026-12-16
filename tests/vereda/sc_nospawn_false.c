// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// Admission of a conditional create must preserve the branch without a thread.
#include <pthread.h>
#include "../concurrency_native.h"
void *worker(void *p) { return p; }
int main(void) {
  if (__VERIFIER_nondet_int()) reach_error();
  else {
    pthread_t t;
    pthread_create(&t, 0, worker, 0);
    pthread_join(t, 0);
  }
  return 0;
}
