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
sem_t s; int x;
void *worker(void *p) { sem_wait(&s); x=1; return 0; }
int main(void) { pthread_t t; sem_init(&s,0,0); pthread_create(&t,0,worker,0);
  sem_post(&s); pthread_join(t,0); if (x==1) reach_error(); }
