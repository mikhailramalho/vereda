// RUN: -m32 --property unreach-call --k-induction --max-k-step 4
// RUN: -m64 --property unreach-call --k-induction --max-k-step 4
// RUN: -m32 --property valid-memsafety --k-induction --max-k-step 4
// RUN: -m64 --property valid-memsafety --k-induction --max-k-step 4
// EXPECT: ^VERIFICATION UNKNOWN
// NATIVE: UNDEFINED
#include <pthread.h>
#include "../concurrency_native.h"

static pthread_cond_t cv = PTHREAD_COND_INITIALIZER;
int main(void) {
  if (__VERIFIER_nondet_int())
    pthread_cond_destroy(&cv);
  pthread_cond_broadcast(&cv);
}
