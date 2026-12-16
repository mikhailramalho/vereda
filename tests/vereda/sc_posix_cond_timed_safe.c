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
pthread_cond_t c=PTHREAD_COND_INITIALIZER;
void *worker(void *p) { return 0; }
int main(void) { struct timespec deadline; deadline.tv_sec=0; deadline.tv_nsec=0; pthread_t t; pthread_create(&t,0,worker,0); pthread_mutex_lock(&m); int r=pthread_cond_timedwait(&c,&m,&deadline); if ((r!=0 && r!=ETIMEDOUT) || 0) reach_error(); pthread_mutex_unlock(&m); pthread_join(t,0); }
