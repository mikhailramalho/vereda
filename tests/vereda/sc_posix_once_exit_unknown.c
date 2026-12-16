// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN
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
pthread_once_t o=PTHREAD_ONCE_INIT;
void init(void) { if (__VERIFIER_nondet_int()) pthread_exit(0); }
void *worker(void *p) { pthread_once(&o,init); return 0; }
int main(void) { pthread_t t; pthread_create(&t,0,worker,0); pthread_join(t,0); }
