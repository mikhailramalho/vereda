// RUN: --property-file %S/properties/unreach-call.prp
// RUN: -m32 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>
#include "../concurrency_native.h"

int x;

void *worker(void *arg) {
  x = 1;
  return 0;
}

int main(void) {
  pthread_t handles[2];
  int index = __VERIFIER_nondet_int();
  __VERIFIER_assume(index == 0 || index == 1);
  pthread_create(&handles[index], 0, worker, 0);
  pthread_join(handles[index], 0);
  if (x != 1) reach_error();
}
