// RUN: --property-file %S/properties/unreach-call.prp
// RUN: -m32 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// After the join every byte bzero wrote is visible to bcmp.
#include <pthread.h>
#include <strings.h>
#include "../concurrency_native.h"

char buf[2] = {1, 1};
const char zero[2];

void *worker(void *arg) {
  bzero(buf, 2);
  return 0;
}

int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
  if (bcmp(buf, zero, 2) != 0) reach_error();
}
