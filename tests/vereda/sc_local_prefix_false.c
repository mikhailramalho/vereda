// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: State 1 .*function worker thread 1\n  twice = 6;.*\n\nState 2 .*function worker thread 1\n  next = 7;
// A worker can fail after local calculations while main is waiting in join.
// Its assignments share a clock with the failing call.
#include <pthread.h>
#include "../concurrency_native.h"

int input = 3;

void *worker(void *arg) {
  volatile int twice, next;
  twice = input * 2;
  next = twice + 1;
  if (next == 7)
    reach_error();
  return 0;
}

int main(void) {
  pthread_t thread;
  pthread_create(&thread, 0, worker, 0);
  pthread_join(thread, 0);
}
