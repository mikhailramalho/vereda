// RUN: -m32 --property-file %S/properties/no-overflow.prp
// RUN: -m64 --property-file %S/properties/no-overflow.prp
// EXPECT: ^VERIFICATION UNKNOWN
// The overflowing calculation needs a non-admitted access earlier in
// the same worker. The defined prefix alone cannot establish an error.
#include <pthread.h>
#include "../concurrency_native.h"
#include <limits.h>
#include <stdlib.h>
static int *values;
static volatile int result;
static void *worker(void *arg) {
  int i = __VERIFIER_nondet_int() == 0;
  values[i] = i;
  result = INT_MAX + i;
  return 0;
}
int main(void) {
  pthread_t thread;
  values = malloc(sizeof *values);
  if (!values) return 0;
  pthread_create(&thread, 0, worker, 0);
  pthread_join(thread, 0);
  free(values);
  return 0;
}
