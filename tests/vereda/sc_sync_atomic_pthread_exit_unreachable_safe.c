// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// An unreachable pthread_exit inside a balanced atomic region does not invalidate the proof.
#include <pthread.h>
#include "../concurrency_native.h"
int x = 0;
void *worker(void *p) {
  __VERIFIER_atomic_begin();
  x = 1;
  if (x == 0) pthread_exit(0);
  __VERIFIER_atomic_end();
  return 0;
}
int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
  if (x != 1) reach_error();
  return 0;
}
