// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_DEREF$
// EXPECT: dereference failure: array bounds violated
#include <pthread.h>
#include "../concurrency_native.h"

static void *worker(void *arg) { return 0; }

int main(void) {
  int n = __VERIFIER_nondet_int();
  __VERIFIER_assume(n >= 1 && n <= 2);
  pthread_t ids[n];
  // The last create writes one past the array.
  for (int i = 0; i <= n; i++) pthread_create(&ids[i], 0, worker, 0);
  for (int i = 0; i <= n; i++) pthread_join(ids[i], 0);
}
