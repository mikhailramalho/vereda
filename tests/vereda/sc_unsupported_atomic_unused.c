// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN
// An unused excluded operation must survive optimization as a capability cut.
#include <pthread.h>
#include "../concurrency_native.h"
int x=0;
void *worker(void *arg) { __atomic_load_n(&x, __ATOMIC_RELAXED); return 0; }
int main(void) { pthread_t t; pthread_create(&t,0,worker,0); pthread_join(t,0); }
