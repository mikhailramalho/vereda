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
pthread_barrier_t b;
void *worker(void *p) { pthread_barrier_wait(&b); reach_error(); return 0; }
int main(void) { pthread_t t; pthread_barrier_init(&b,0,2); pthread_create(&t,0,worker,0); if (0) reach_error(); }
