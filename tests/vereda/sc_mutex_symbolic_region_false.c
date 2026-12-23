// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// The writer takes no lock. Its symbolic address can alias the protected
// byte, so the two reads must be allowed to observe different values.
#include <pthread.h>
#include <stdatomic.h>
#include "../concurrency_native.h"

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static _Atomic int data[2];

static void *writer(void *arg) {
  int i = __VERIFIER_nondet_int();
  __VERIFIER_assume(i >= 0 && i < 2);
  data[i] = 1;
  return 0;
}

int main(void) {
  pthread_t t;
#ifndef VEREDA_NATIVE
  pthread_create(&t, 0, writer, 0);
#endif
  pthread_mutex_lock(&lock);
  int before = data[1];
#ifdef VEREDA_NATIVE
  pthread_create(&t, 0, writer, 0);
#endif
  int after = data[1];
  pthread_mutex_unlock(&lock);
  pthread_join(t, 0);
  if (before != after) reach_error();
}
