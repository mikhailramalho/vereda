// RUN: --property-file %S/properties/unreach-call.prp
// RUN: -m32 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT: invalid pthread handle storage
#include <pthread.h>
#include "../concurrency_native.h"

int slot;

void *worker(void *arg) { return 0; }

int main(void) {
  pthread_t handles[2];
  slot = __VERIFIER_nondet_int() & 3;
  pthread_create(&handles[slot], 0, worker, 0);
  return 0;
}
