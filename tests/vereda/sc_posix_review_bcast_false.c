// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
#include "sc_posix_review.h"
pthread_mutex_t m=PTHREAD_MUTEX_INITIALIZER; pthread_cond_t c=PTHREAD_COND_INITIALIZER; int go, woke;
#ifdef VEREDA_NATIVE
static pthread_barrier_t reads;
#endif
void *w(void *a){ pthread_mutex_lock(&m); while(!go) pthread_cond_wait(&c,&m); int k=woke; pthread_mutex_unlock(&m);
#ifdef VEREDA_NATIVE
pthread_barrier_wait(&reads);
#endif
 pthread_mutex_lock(&m); woke=k+1; pthread_mutex_unlock(&m); return 0; }
int main(void){ pthread_t t1,t2;
#ifdef VEREDA_NATIVE
pthread_barrier_init(&reads,0,2);
#endif
 pthread_create(&t1,0,w,0); pthread_create(&t2,0,w,0);
 pthread_mutex_lock(&m); go=1; pthread_cond_broadcast(&c); pthread_mutex_unlock(&m); pthread_join(t1,0); pthread_join(t2,0); A(woke==2); }
