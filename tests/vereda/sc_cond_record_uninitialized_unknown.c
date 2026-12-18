// RUN: --property-file %S/properties/unreach-call.prp
// RUN: -m32 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN:.*invalid synchronization, shared storage or initialization
// NATIVE: UNDEFINED
#include <pthread.h>
#include "../concurrency_native.h"

struct item { int value; pthread_cond_t cond; } a, b;
struct item *chosen;

static void *worker(void *arg) {
  pthread_cond_signal(&chosen->cond);
  return 0;
}

int main(void) {
  pthread_cond_init(&a.cond, 0);
  chosen = __VERIFIER_nondet_int() ? &a : &b;
  pthread_t thread;
  pthread_create(&thread, 0, worker, 0);
  pthread_join(thread, 0);
}
