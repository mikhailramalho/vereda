// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include "sc_posix_review.h"
pthread_mutex_t m=PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t c=PTHREAD_COND_INITIALIZER;
void *worker(void *p) { return 0; }
static void wait_twice(void) {
  struct timespec deadline; deadline.tv_sec=0; deadline.tv_nsec=0;
  for (int i=0; i<2; ++i) {
    int r=pthread_cond_timedwait(&c,&m,&deadline);
    A(r==0 || r==ETIMEDOUT);
  }
}
int main(void) {
  pthread_t t; pthread_create(&t,0,worker,0);
  pthread_mutex_lock(&m); wait_twice(); pthread_mutex_unlock(&m);
  pthread_join(t,0);
}
