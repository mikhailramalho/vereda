// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>
#include "../concurrency_native.h"
static pthread_t handles[2] = {0, 0};
static int value;
static void *worker(void *arg) { value = 42; return 0; }
int main(void) {
  pthread_t *selected = &handles[__VERIFIER_nondet_int() & 1];
  pthread_create(selected, 0, worker, 0);
  pthread_join(*selected, 0);
  if (value != 42) reach_error();
  return 0;
}
