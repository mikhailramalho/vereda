// RUN: -m32 --property unreach-call --k-induction --max-k-step 4
// RUN: -m64 --property unreach-call --k-induction --max-k-step 4
// RUN: -m32 --property valid-memsafety --k-induction --max-k-step 4
// RUN: -m64 --property valid-memsafety --k-induction --max-k-step 4
// EXPECT: ^VERIFICATION UNKNOWN
// NATIVE: UNDEFINED
#include <pthread.h>
#include "../concurrency_native.h"

static pthread_cond_t cv;
int main(void) {
  pthread_condattr_t a;
  pthread_condattr_init(&a);
  pthread_condattr_destroy(&a);
  pthread_cond_init(&cv, &a);
}
