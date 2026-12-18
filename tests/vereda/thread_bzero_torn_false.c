// RUN: --property-file %S/properties/unreach-call.prp
// RUN: -m32 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// bzero and bcmp step byte by byte: bcmp can compare a half-cleared buffer.
// The schedule lies inside one library call, which sc_native cannot force.
#include <pthread.h>
#include <strings.h>
#include "../concurrency_native.h"

char buf[2] = {1, 1};
const char half[2] = {0, 1};

void *worker(void *arg) {
  bzero(buf, 2);
  return 0;
}

int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  if (bcmp(buf, half, 2) == 0) reach_error();
  pthread_join(t, 0);
}
