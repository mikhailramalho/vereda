// RUN: --property-file %S/properties/unreach-call.prp
// RUN: -m32 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN:.*invalid synchronization, shared storage or initialization
#include <pthread.h>
#include "../concurrency_native.h"

static pthread_attr_t a, b, *selected;
static void *worker(void *arg) { return arg; }

int main(void) {
  pthread_t thread;
  pthread_attr_init(&a);
  pthread_attr_init(&b);
  selected = __VERIFIER_nondet_int() ? &a : &b;
  pthread_attr_destroy(&b);
  pthread_create(&thread, selected, worker, 0);
  pthread_join(thread, 0);
}
