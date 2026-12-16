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
pthread_barrier_t b; int x,y;
void *worker(void *p) { x=7; pthread_barrier_wait(&b); if (y!=7) reach_error(); pthread_barrier_wait(&b); return 0; }
int main(void) { pthread_t t; pthread_barrier_init(&b,0,2); pthread_create(&t,0,worker,0); y=7; pthread_barrier_wait(&b); if (x!=7) reach_error(); pthread_barrier_wait(&b); pthread_join(t,0); }
