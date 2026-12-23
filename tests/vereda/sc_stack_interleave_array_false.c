// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
#include <pthread.h>
#include "../concurrency_native.h"

static void *writer(void *arg) {
  ((int *)arg)[1] = 1;
  return 0;
}

int main(void) {
  pthread_t t;
  int loc[4] = {0};
#ifndef VEREDA_NATIVE
  pthread_create(&t, 0, writer, loc);
#endif
  int before = loc[1];
#ifdef VEREDA_NATIVE
  // The native wrapper runs the worker to completion between the reads.
  pthread_create(&t, 0, writer, loc);
#endif
  int after = loc[1];
  pthread_join(t, 0);
  if (before != after) reach_error();
  return 0;
}
