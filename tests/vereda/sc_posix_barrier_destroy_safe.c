// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Destruction after the last phase completed keeps the path and its data.
#include <pthread.h>
#ifdef VEREDA_NATIVE
#include <stdlib.h>
static void reach_error(void) { _Exit(42); }
#else
extern void reach_error(void);
#endif
pthread_barrier_t b; int x;
void *worker(void *p) { x = 7; pthread_barrier_wait(&b); return 0; }
int main(void) { pthread_t t; pthread_barrier_init(&b, 0, 2); pthread_create(&t, 0, worker, 0);
  pthread_barrier_wait(&b); pthread_barrier_destroy(&b); if (x != 7) reach_error(); pthread_join(t, 0); }
