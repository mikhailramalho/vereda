// RUN: -m32 --property valid-memsafety --k-induction --max-k-step 4
// RUN: -m64 --property valid-memsafety --k-induction --max-k-step 4
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Repeated uses must start after destruction on every back edge.
#include <pthread.h>
#include "../concurrency_native.h"

int main(void) {
  pthread_cond_t condition;
  unsigned n = __VERIFIER_nondet_int();
  while (n--) {
    pthread_cond_init(&condition, 0);
    pthread_cond_broadcast(&condition);
    pthread_cond_destroy(&condition);
  }
}
