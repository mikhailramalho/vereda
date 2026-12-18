// RUN: --property-file %S/properties/unreach-call.prp
// RUN: -m32 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Two proved sections, one per thread, may take equal step ranks. Their
// slots must not interleave, or one update would be lost. Local steps
// before each lock share its clock and join the section.
#include <pthread.h>
#include "../concurrency_native.h"

pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;
int x;

void *worker(void *arg) {
  int k = __VERIFIER_nondet_int();
  __VERIFIER_assume(k == 1);
  int step = k * 2 - 1;
  pthread_mutex_lock(&m);
  int old = x;
  x = old + step;
  pthread_mutex_unlock(&m);
  return 0;
}

int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  int k = __VERIFIER_nondet_int();
  __VERIFIER_assume(k == 1);
  int step = k + 1;
  pthread_mutex_lock(&m);
  int old = x;
  x = old + step;
  pthread_mutex_unlock(&m);
  pthread_join(t, 0);
  if (x != 3) reach_error();
}
