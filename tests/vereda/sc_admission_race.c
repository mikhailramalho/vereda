// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT: ^VERIFICATION FAILED$
// In one schedule the worker returns before the stack argument expires.
// Both writes can occur in that schedule without an intervening join.
#include <pthread.h>
#include "../concurrency_native.h"
static int data;
static void *worker(void *arg) {
  data = *(int *)arg;
  return 0;
}
static pthread_t thread;
__attribute__((noinline)) static void launch(void) {
  int n = 7;
  pthread_create(&thread, 0, worker, &n);
  data = 8;
}
int main(void) {
  launch();
  pthread_join(thread, 0);
  return 0;
}
