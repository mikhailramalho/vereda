// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Native schedule: POSIX handshakes make the checked state deterministic.
#include <pthread.h>
#include <semaphore.h>
#include <errno.h>
#include "../concurrency_native.h"
pthread_once_t o=PTHREAD_ONCE_INIT; int x;
void init(void) { x++; }
void *worker(void *p) { pthread_once(&o,init); if (x!=1) reach_error(); return 0; }
int main(void) { pthread_t a,b; pthread_create(&a,0,worker,0); pthread_create(&b,0,worker,0); pthread_once(&o,init); pthread_join(a,0); pthread_join(b,0); }
