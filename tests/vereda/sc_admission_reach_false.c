// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp --fresh-solver
// EXPECT: ^VERIFICATION FAILED$
// The bad index on an alternative path must not suppress a checked
// error call on the path with the valid index.
#include <pthread.h>
#include "../concurrency_native.h"
static int table[1];
static void *worker(void *arg) {
  int i = __VERIFIER_nondet_int() == 0;
  table[i] = 1;
  if (table[0] == 1) reach_error();
  return 0;
}
int main(void) {
  pthread_t thread;
  pthread_create(&thread, 0, worker, 0);
  pthread_join(thread, 0);
  return 0;
}
