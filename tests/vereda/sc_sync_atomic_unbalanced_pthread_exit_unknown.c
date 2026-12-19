// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN
// NATIVE: UNDEFINED
// An unbalanced atomic region exiting via pthread_exit is outside admission.
#include <pthread.h>
#include "../concurrency_native.h"
int x = 0;
static void begin_atomic(void) { __VERIFIER_atomic_begin(); }
void *worker(void *p) {
  begin_atomic();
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
