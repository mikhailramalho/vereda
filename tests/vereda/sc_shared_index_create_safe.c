// RUN: --property-file %S/properties/unreach-call.prp
// RUN: -m32 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>
#include "../concurrency_native.h"

int x, slot;

void *worker(void *arg) {
  x = 1;
  return 0;
}

int main(void) {
  pthread_t handles[2];
  slot = __VERIFIER_nondet_int() & 1;
  int index = slot;
  pthread_create(&handles[index], 0, worker, 0);
  pthread_join(handles[index], 0);
  if (x != 1) reach_error();
}
