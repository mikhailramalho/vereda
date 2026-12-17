// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN
#include <pthread.h>
#include "../concurrency_native.h"
pthread_t t;
void *worker(void *arg) {
  *(int *)arg = 1;
  return 0;
}
__attribute__((noinline)) void launch(void) {
  int local = 0;
  pthread_create(&t, 0, worker, &local);
}
int main(void) {
  launch();
  pthread_join(t, 0);
}
