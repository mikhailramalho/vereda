// RUN: --property-file %S/properties/unreach-call.prp
// RUN: -m32 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// Two proved sections, one per thread. The worker sees main's update only
// if main's whole section comes first, which equal step ranks allow and the
// thread tie-break orders. Local steps before each lock join the section.
// Native replay runs main's section before create.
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
  if (old == 2) reach_error();
  return 0;
}

int main(void) {
  pthread_t t;
#ifndef VEREDA_NATIVE
  pthread_create(&t, 0, worker, 0);
#endif
  int k = __VERIFIER_nondet_int();
  __VERIFIER_assume(k == 1);
  int step = k + 1;
  pthread_mutex_lock(&m);
  int old = x;
  x = old + step;
  pthread_mutex_unlock(&m);
#ifdef VEREDA_NATIVE
  pthread_create(&t, 0, worker, 0);
#endif
  pthread_join(t, 0);
}
