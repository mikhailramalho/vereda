// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Native schedule: POSIX handshakes make the checked state deterministic.
#include <pthread.h>
#include <semaphore.h>
#include <errno.h>
#ifdef VEREDA_NATIVE
#include <stdlib.h>
static void reach_error(void) { _Exit(42); }
#else
extern void reach_error(void);
#endif
pthread_mutex_t m=PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t c=PTHREAD_COND_INITIALIZER; int x; sem_t ready;
void *worker(void *p) { sem_wait(&ready); pthread_mutex_lock(&m); x=7; pthread_cond_signal(&c); pthread_mutex_unlock(&m); return 0; }
int main(void) { pthread_t t; sem_init(&ready,0,0); pthread_create(&t,0,worker,0); pthread_mutex_lock(&m); sem_post(&ready); pthread_cond_wait(&c,&m); int observed=x; x=3; if (x!=3 || (observed!=0 && observed!=7)) reach_error(); pthread_mutex_unlock(&m); pthread_join(t,0); }
