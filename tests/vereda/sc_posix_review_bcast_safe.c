// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN: unbounded condition-wait loop: spurious wakeups require a loop invariant$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// MODE: THOROUGH
#include "sc_posix_review.h"
pthread_mutex_t m=PTHREAD_MUTEX_INITIALIZER; pthread_cond_t c=PTHREAD_COND_INITIALIZER; int go, woke;
void *w(void *a){ pthread_mutex_lock(&m); while(!go) pthread_cond_wait(&c,&m); woke++; pthread_mutex_unlock(&m); return 0; }
int main(void){ pthread_t t1,t2; pthread_create(&t1,0,w,0); pthread_create(&t2,0,w,0);
 pthread_mutex_lock(&m); go=1; pthread_cond_broadcast(&c); pthread_mutex_unlock(&m); pthread_join(t1,0); pthread_join(t2,0); A(woke==2); }
