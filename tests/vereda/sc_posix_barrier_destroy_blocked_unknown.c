// NATIVE: UNDEFINED
// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN
// The worker may be blocked in the barrier, or arrive after it is destroyed.
#include <pthread.h>
#ifdef VEREDA_NATIVE
#include <stdlib.h>
static void reach_error(void) { _Exit(42); }
#else
extern void reach_error(void);
#endif
pthread_barrier_t b;
void *worker(void *p) { pthread_barrier_wait(&b); return 0; }
int main(void) { pthread_t t; pthread_barrier_init(&b, 0, 2); pthread_create(&t, 0, worker, 0);
  pthread_barrier_destroy(&b); return 0; }
