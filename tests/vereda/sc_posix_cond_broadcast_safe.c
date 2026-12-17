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
pthread_cond_t c; int x; sem_t ready;
void *worker(void *p) { pthread_mutex_lock(&m); sem_post(&ready); pthread_cond_wait(&c,&m); if (x!=0 && x!=7) reach_error(); pthread_mutex_unlock(&m); return 0; }
int main(void) { pthread_t a,b; sem_init(&ready,0,0); pthread_cond_init(&c,0); pthread_create(&a,0,worker,0); pthread_create(&b,0,worker,0); sem_wait(&ready); sem_wait(&ready); pthread_mutex_lock(&m); x=7; pthread_cond_broadcast(&c); pthread_mutex_unlock(&m); pthread_join(a,0); pthread_join(b,0); }
