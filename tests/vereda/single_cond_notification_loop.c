// RUN: -m32 --property unreach-call --k-induction --max-k-step 4
// RUN: -m64 --property unreach-call --k-induction --max-k-step 4
// RUN: -m32 --property valid-memsafety --k-induction --max-k-step 4
// RUN: -m64 --property valid-memsafety --k-induction --max-k-step 4
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>
#include "../concurrency_native.h"

static pthread_cond_t cv = PTHREAD_COND_INITIALIZER;
int main(void) {
  unsigned i = 0, n = __VERIFIER_nondet_int();
  while (i < n) {
    if (i & 1)
      pthread_cond_broadcast(&cv);
    else
      pthread_cond_signal(&cv);
    ++i;
  }
  if (i != n) reach_error();
}
