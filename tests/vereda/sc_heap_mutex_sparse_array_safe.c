// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Only the two initialized elements can be selected from a large allocation.
#include <pthread.h>
#include <stdlib.h>
#include "../concurrency_native.h"
int value;
static void *worker(void *arg) {
  pthread_mutex_t *locks = arg;
  int i = __VERIFIER_nondet_int();
  __VERIFIER_assume(i >= 0 && i < 2);
  pthread_mutex_lock(&locks[i]);
  value = 7;
  pthread_mutex_unlock(&locks[i]);
  return 0;
}
int main(void) {
  pthread_mutex_t *locks = malloc(1000 * sizeof(*locks));
  __VERIFIER_assume(locks != 0);
  pthread_mutex_init(&locks[0], 0);
  pthread_mutex_init(&locks[1], 0);
  pthread_t t;
  pthread_create(&t, 0, worker, locks);
  pthread_join(t, 0);
  if (value != 7) reach_error();
  return 0;
}
