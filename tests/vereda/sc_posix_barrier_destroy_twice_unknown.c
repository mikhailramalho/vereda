// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN
// A second destruction is undefined.
#include <pthread.h>
pthread_barrier_t b;
void *worker(void *p) { return 0; }
int main(void) { pthread_t t; pthread_barrier_init(&b, 0, 1); pthread_create(&t, 0, worker, 0);
  pthread_barrier_wait(&b); pthread_barrier_destroy(&b); pthread_barrier_destroy(&b);
  pthread_join(t, 0); }
