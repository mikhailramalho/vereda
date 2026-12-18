// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL
#include <pthread.h>
#include "../concurrency_native.h"
// Republishing live shared storage through a global is supported.
int *slot;
void *worker(void *arg) {
  slot = arg;
  return 0;
}
int main(void) {
  int local = 0;
  pthread_t t;
  pthread_create(&t, 0, worker, &local);
  pthread_join(t, 0);
}
