// RUN: --k-induction --max-k-step 1 --property-file %S/properties/unreach-call.prp
// EXPECT: Threads detected, using bounded SC exploration without induction
// EXPECT: ^VERIFICATION UNKNOWN: no verdict up to bound 1$
// The safety check beyond the first visit requires more SC coverage.
#include <pthread.h>
#include "../concurrency_native.h"

int data[4];
void *worker(void *arg) {
  data[3] = 7;
  return 0;
}

int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
  for (int i = 0; i < 4; ++i)
    if (data[i] == 1) reach_error();
  return 0;
}
