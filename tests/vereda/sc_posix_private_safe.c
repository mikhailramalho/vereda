// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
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
pthread_once_t o=PTHREAD_ONCE_INIT; int x;
void init(void) { x++; }
void *worker(void *p) { return 0; }
int main(void) { pthread_t t; pthread_once_t local=PTHREAD_ONCE_INIT; pthread_barrier_t b; sem_t s;
  pthread_create(&t,0,worker,0); pthread_once(&local,init); pthread_once(&local,init);
  pthread_barrier_init(&b,0,1); int r=pthread_barrier_wait(&b); sem_init(&s,0,1); sem_wait(&s);
  pthread_join(t,0); if (x!=1 || r!=PTHREAD_BARRIER_SERIAL_THREAD) reach_error(); }
