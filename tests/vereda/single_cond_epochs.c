// RUN: -m32 --property unreach-call --k-induction --max-k-step 4
// RUN: -m64 --property unreach-call --k-induction --max-k-step 4
// RUN: -m32 --property valid-memsafety --k-induction --max-k-step 4
// RUN: -m64 --property valid-memsafety --k-induction --max-k-step 4
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>
#include "../concurrency_native.h"

static pthread_cond_t cv;
int main(void) {
  pthread_condattr_t a;
  pthread_condattr_init(&a);
  pthread_cond_init(&cv, &a);
  pthread_condattr_destroy(&a);
  if (pthread_cond_destroy(&cv)) return 0;
  if (pthread_cond_init(&cv, 0)) return 0;
  if (pthread_cond_signal(&cv)) reach_error();
  pthread_cond_destroy(&cv);
}
