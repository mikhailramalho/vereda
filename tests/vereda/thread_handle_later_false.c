// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_DEREF$
// EXPECT: late\.
#include <pthread.h>
#include "../concurrency_native.h"

static void *worker(void *arg) { return 0; }

static void *late(void *arg) { int *p = arg; p[1] = 1; return 0; }

int main(void) {
  pthread_t ids[2], t;
  int cell[1] = {0};
  int k = __VERIFIER_nondet_int();
  __VERIFIER_assume(k == 0 || k == 1);
  // Both handles fit. The path that continues must keep its later worker.
  pthread_create(&ids[k], 0, worker, 0);
  pthread_join(ids[k], 0);
  if (k == 0) {
    pthread_create(&t, 0, late, cell);
    pthread_join(t, 0);
  }
}
