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
sem_t gate;
void *worker(void *p) { return 0; }
int main(void) { pthread_t t; pthread_create(&t,0,worker,0); sem_init(&gate,0,1); int a=sem_trywait(&gate), b=sem_trywait(&gate); sem_post(&gate); int c=sem_wait(&gate); pthread_join(t,0); if (a!=0 || b!=-1 || c!=0 || 0) reach_error(); }
