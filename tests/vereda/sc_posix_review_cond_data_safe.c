// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN: unbounded condition-wait loop: spurious wakeups require a loop invariant$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
#include "sc_posix_review.h"
pthread_mutex_t m=PTHREAD_MUTEX_INITIALIZER; pthread_cond_t c=PTHREAD_COND_INITIALIZER; int ready, data;
void *p(void *a){ pthread_mutex_lock(&m); data=42; ready=1; pthread_cond_signal(&c); pthread_mutex_unlock(&m); return 0; }
int main(void){ pthread_t t; pthread_create(&t,0,p,0); pthread_mutex_lock(&m); while(!ready) pthread_cond_wait(&c,&m); A(data==42); pthread_mutex_unlock(&m); pthread_join(t,0); }
