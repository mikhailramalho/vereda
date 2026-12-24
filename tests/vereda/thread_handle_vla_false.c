// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_DEREF$
// EXPECT: dereference failure: array bounds violated
#include <pthread.h>
#include <stdint.h>
#include "../concurrency_native.h"

static void *worker(void *arg) { return 0; }

int main(void) {
  size_t n = __VERIFIER_nondet_int() ? 1 : SIZE_MAX / sizeof(pthread_t) + 1;
  pthread_t ids[n];
  pthread_create(&ids[0], 0, worker, 0);
  pthread_join(ids[0], 0);
}
