// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: Thread invariant excludes all error calls
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The SC walk refuses this program, which calls no error function; the
// thread invariant proves it.
#include <pthread.h>
#include <semaphore.h>
#include <errno.h>
#ifdef VEREDA_NATIVE
#include <stdlib.h>
static void reach_error(void) { _Exit(42); }
static int __VERIFIER_nondet_int(void) { return 0; }
#else
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
#endif
sem_t s; pthread_barrier_t b; pthread_once_t o=PTHREAD_ONCE_INIT;
pthread_cond_t c=PTHREAD_COND_INITIALIZER;
pthread_mutex_t ma=PTHREAD_MUTEX_INITIALIZER, mb=PTHREAD_MUTEX_INITIALIZER;
void init(void) {}
void *wait_a(void *p) { pthread_mutex_lock(&ma); pthread_cond_wait(&c,&ma); pthread_mutex_unlock(&ma); return 0; }
void *wait_b(void *p) { pthread_mutex_lock(&mb); pthread_cond_wait(&c,&mb); pthread_mutex_unlock(&mb); return 0; }
void *worker(void *p) { return 0; }
int main(void) { pthread_t t,a,bth; pthread_create(&t,0,worker,0); if (__VERIFIER_nondet_int()) { pthread_create(&a,0,wait_a,0); pthread_create(&bth,0,wait_b,0); } pthread_join(t,0); }
