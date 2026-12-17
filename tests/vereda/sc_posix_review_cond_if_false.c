// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
#include "sc_posix_review.h"
pthread_mutex_t m=PTHREAD_MUTEX_INITIALIZER; pthread_cond_t c=PTHREAD_COND_INITIALIZER; int ready;
#ifdef VEREDA_NATIVE
static sem_t hold_writer;
static int spurious(pthread_cond_t *cond, pthread_mutex_t *mutex) {
  const struct timespec past={0,0};
  int r=pthread_cond_timedwait(cond,mutex,&past);
  if (r!=0 && r!=ETIMEDOUT) _Exit(43);
  return 0;
}
#define pthread_cond_wait spurious
#endif
void *p(void *a){
#ifdef VEREDA_NATIVE
sem_wait(&hold_writer);
#endif
 pthread_mutex_lock(&m); ready=1; pthread_cond_signal(&c); pthread_mutex_unlock(&m); return 0; }
int main(void){ pthread_t t;
#ifdef VEREDA_NATIVE
sem_init(&hold_writer,0,0);
#endif
pthread_create(&t,0,p,0); pthread_mutex_lock(&m); if(!ready) pthread_cond_wait(&c,&m); A(ready==1); pthread_mutex_unlock(&m); pthread_join(t,0); }
