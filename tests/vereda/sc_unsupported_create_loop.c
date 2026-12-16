// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN
// Reached excluded construct: create_loop. Native execution completes without an assertion violation.
#include <pthread.h>
#include "../concurrency_native.h"
int x = 0;
void *worker(void *a) { x = 1; return 0; }
int main(void) { pthread_t t; for(int i=0; i<__VERIFIER_nondet_int(); ++i) { pthread_create(&t, 0, worker, 0); pthread_join(t, 0); } }
