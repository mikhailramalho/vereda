// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_DEREF$
// EXPECT: dereference failure: array bounds violated
#include <pthread.h>
#include "../concurrency_native.h"

static void *worker(void *arg) { return 0; }

int main(void) {
  pthread_t ids[2];
  int i = __VERIFIER_nondet_int();
  __VERIFIER_assume(i >= 0 && i <= 2);
  pthread_create(&ids[i], 0, worker, 0);
  pthread_join(ids[i], 0);
}
