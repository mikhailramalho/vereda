// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_DEREF$
#include <pthread.h>
#include "../concurrency_native.h"

static void *worker(void *arg) { return 0; }

int main(void) {
  pthread_t ids[2];
  pthread_create(ids + 2, 0, worker, 0);
}
