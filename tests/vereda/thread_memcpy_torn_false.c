// RUN: --property-file %S/properties/unreach-call.prp
// RUN: -m32 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// A memcpy is a sequence of byte accesses, not one indivisible write:
// main can see the first byte copied and the second one not yet.
// The schedule lies inside one library call, which sc_native cannot force.
#include <pthread.h>
#include <string.h>
#include "../concurrency_native.h"

char buf[2] = {'x', 'x'};

void *worker(void *arg) {
  memcpy(buf, "ab", 2);
  return 0;
}

int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  char first = buf[0], second = buf[1];
  if (first == 'a' && second == 'x') reach_error();
  pthread_join(t, 0);
}
