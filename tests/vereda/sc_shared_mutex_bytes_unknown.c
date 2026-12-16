// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN
#include <pthread.h>
#include "../concurrency_native.h"
// Symbolic pointers cannot bypass the synchronization model's opaque bytes.
pthread_mutex_t mutex=PTHREAD_MUTEX_INITIALIZER; void *slot=&mutex; int observed;
void *worker(void *arg) { if(!__VERIFIER_nondet_int()) observed=*(int *)slot; return 0; }
int main(void) {
 pthread_t t; pthread_create(&t,0,worker,0); pthread_join(t,0); return 0;
}
