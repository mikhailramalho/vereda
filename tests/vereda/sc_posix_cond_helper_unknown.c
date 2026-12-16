// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN: unbounded condition-wait loop: spurious wakeups require a loop invariant$
#include "sc_posix_review.h"
pthread_mutex_t m=PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t c=PTHREAD_COND_INITIALIZER;
int ready;
static void wait_once(void) {
  struct timespec deadline; deadline.tv_sec=0; deadline.tv_nsec=0;
  int r=pthread_cond_timedwait(&c,&m,&deadline);
  A(r==0 || r==ETIMEDOUT);
}
void *worker(void *p) {
  pthread_mutex_lock(&m); ready=1;
  pthread_cond_signal(&c); pthread_mutex_unlock(&m);
  return 0;
}
int main(void) {
  pthread_t t; pthread_create(&t,0,worker,0);
  pthread_mutex_lock(&m);
  while (!ready) wait_once();
  A(ready==1); pthread_mutex_unlock(&m); pthread_join(t,0);
}
