// RUN: --property-file %S/properties/unreach-call.prp --max-k-step 4
// EXPECT: ^VERIFICATION UNKNOWN
// An unbounded nondeterministic creation loop leaves a reachable coverage cut. Native replay terminates safely.
#include <pthread.h>
#include "../concurrency_native.h"
int x = 0;
void *worker(void *a) { x = 1; return 0; }
int main(void) { pthread_t t; for(int i=0; i<__VERIFIER_nondet_int(); ++i) { pthread_create(&t, 0, worker, 0); pthread_join(t, 0); } }
