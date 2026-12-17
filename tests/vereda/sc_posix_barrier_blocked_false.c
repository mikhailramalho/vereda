// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
#include <pthread.h>
#include <semaphore.h>
#include <errno.h>
#ifdef VEREDA_NATIVE
#include <stdlib.h>
static void reach_error(void) { _Exit(42); }
#else
extern void reach_error(void);
#endif
pthread_barrier_t b; int x;
void *worker(void *p) { x=1; pthread_barrier_wait(&b); return 0; }
int main(void) { pthread_t t; pthread_barrier_init(&b,0,2); pthread_create(&t,0,worker,0);
  pthread_barrier_wait(&b); if (x==1) reach_error(); pthread_join(t,0); }
