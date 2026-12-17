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
pthread_barrier_t b; int x,y;
void *worker(void *p) { int r=pthread_barrier_wait(&b); x=(r==PTHREAD_BARRIER_SERIAL_THREAD); return 0; }
int main(void) { pthread_t t; pthread_barrier_init(&b,0,2); pthread_create(&t,0,worker,0); int r=pthread_barrier_wait(&b); y=(r==PTHREAD_BARRIER_SERIAL_THREAD); pthread_join(t,0); if (x+y!=1) reach_error(); }
