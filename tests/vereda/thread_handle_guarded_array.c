// RUN: --property-file %S/properties/unreach-call.prp
// RUN: -m32 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>
#include <stdlib.h>
#include "../concurrency_native.h"
static int result[2];
static int n;
static pthread_t *ids;
static void *worker(void *arg) {
  int i = (int)(long)arg;
  result[i] = 1;
  return 0;
}
int main(void) {
  n = __VERIFIER_nondet_int();
  __VERIFIER_assume(n >= 1 && n <= 2);
  ids = malloc(n * sizeof(*ids));
  if (!ids) return 0;
  for (int i = 0; i < n; ++i)
    __VERIFIER_assume(pthread_create(&ids[i], 0, worker, (void *)(long)i) == 0);
  for (int i = 0; i < n; ++i) pthread_join(ids[i], 0);
  free(ids);
  if (result[0] != 1) reach_error();
  return 0;
}
