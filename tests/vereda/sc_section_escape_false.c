// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// A foreign read through an escaped pointer observes the intermediate
// value. Native replay starts the reader between the two stores.
#include <pthread.h>
#include "../concurrency_native.h"

pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;
_Atomic int x;
int protected;

void *reader(void *arg) {
  _Atomic int *p = arg;
  if (*p == 1) reach_error();
  return 0;
}

int main(void) {
  pthread_t t;
#ifndef VEREDA_NATIVE
  pthread_create(&t, 0, reader, &x);
#endif
  pthread_mutex_lock(&m);
  protected++;
  x = 1;
#ifdef VEREDA_NATIVE
  pthread_create(&t, 0, reader, &x);
#endif
  x = 2;
  pthread_mutex_unlock(&m);
  pthread_join(t, 0);
}
