// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
#include "sc_posix_review.h"
pthread_mutex_t m=PTHREAD_MUTEX_INITIALIZER; pthread_cond_t c=PTHREAD_COND_INITIALIZER; int ready, data;
#ifdef VEREDA_NATIVE
static sem_t hold_writer;
#endif
void *p(void *a){ pthread_mutex_lock(&m); ready=1; pthread_cond_signal(&c); pthread_mutex_unlock(&m);
#ifdef VEREDA_NATIVE
sem_wait(&hold_writer);
#endif
data=42; return 0; }
int main(void){ pthread_t t;
#ifdef VEREDA_NATIVE
sem_init(&hold_writer,0,0);
#endif
pthread_create(&t,0,p,0); pthread_mutex_lock(&m); while(!ready) pthread_cond_wait(&c,&m); A(data==42); pthread_mutex_unlock(&m); pthread_join(t,0); }
