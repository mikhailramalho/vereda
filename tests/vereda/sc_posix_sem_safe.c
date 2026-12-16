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
sem_t gate; int x;
void *worker(void *p) { sem_wait(&gate); if (x != 7) reach_error(); return 0; }
int main(void) { pthread_t t; sem_init(&gate,0,0); pthread_create(&t,0,worker,0); x=7; sem_post(&gate); pthread_join(t,0); if (x != 7) reach_error(); }
