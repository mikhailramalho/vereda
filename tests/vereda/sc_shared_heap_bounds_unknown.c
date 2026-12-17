// RUN: --property-file %S/properties/unreach-call.prp --force-malloc-success
// EXPECT: ^VERIFICATION UNKNOWN
// A valid later access cannot discharge the earlier out-of-bounds case.
#include <pthread.h>
#include <stdlib.h>
#include "../concurrency_native.h"

int *data;

void *worker(void *arg) {
  int i = __VERIFIER_nondet_int();
  __VERIFIER_assume(i >= 0 && i <= 2);
  data[i] = 1;
  data[0] = 2;
  return 0;
}

int main(void) {
  pthread_t t;
  data = calloc(2, sizeof(int));
  if (!data) return 0;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
  if (data[0] != 2) reach_error();
  return 0;
}
