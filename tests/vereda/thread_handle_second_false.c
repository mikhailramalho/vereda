// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_DEREF$
// EXPECT: line 17  dereference failure: array bounds violated
#include <pthread.h>
#include "../concurrency_native.h"

static void *worker(void *arg) { return 0; }

static int g;
static void *late(void *arg) { g = 1; return 0; }

int main(void) {
  pthread_t ids[1], t;
  int k = __VERIFIER_nondet_int();
  __VERIFIER_assume(k == 0 || k == 1);
  pthread_create(&ids[k], 0, worker, 0);
  pthread_join(ids[k], 0);
  pthread_create(&t, 0, late, 0);
  pthread_join(t, 0);
}
