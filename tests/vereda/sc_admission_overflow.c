// RUN: -m32 --property-file %S/properties/no-overflow.prp
// RUN: -m64 --property-file %S/properties/no-overflow.prp
// EXPECT: ^VERIFICATION FAILED$
// NATIVE: UNDEFINED
// An unjoined worker can run while the stack argument is still alive.
#include <pthread.h>
#include "../concurrency_native.h"
#include <limits.h>
static volatile int result;
static void *worker(void *arg) {
  result = *(int *)arg + 1;
  return 0;
}
int main(void) {
  pthread_t thread;
  int n = INT_MAX;
  pthread_create(&thread, 0, worker, &n);
  return 0;
}
