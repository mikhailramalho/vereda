// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include "sc_posix_review.h"
pthread_mutex_t m=PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t c=PTHREAD_COND_INITIALIZER;
int ready=1;
void *worker(void *p) { return 0; }
static void wait_ready(void) {
  while (!ready) pthread_cond_wait(&c,&m);
}
int main(void) {
  pthread_t t; pthread_create(&t,0,worker,0);
  pthread_mutex_lock(&m); wait_ready(); A(ready==1); pthread_mutex_unlock(&m);
  pthread_join(t,0);
}
