// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT: ^VERIFICATION UNKNOWN
// A race with the post-return store needs a worker that outlives its
// argument. A supported schedule cannot justify that counterexample.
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
}
int main(void) {
  launch();
  data = 8;
  pthread_join(thread, 0);
  return 0;
}
