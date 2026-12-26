// RUN: -m32 --property unreach-call --k-induction --max-k-step 4
// RUN: -m64 --property unreach-call --k-induction --max-k-step 4
// EXPECT: ^VERIFICATION FAILED$
#include <pthread.h>
#include "../concurrency_native.h"

static pthread_cond_t cv;
int main(void) {
  pthread_cond_init(&cv, 0);
  pthread_cond_destroy(&cv);
  pthread_cond_init(&cv, 0);
  if (!pthread_cond_broadcast(&cv)) reach_error();
}
