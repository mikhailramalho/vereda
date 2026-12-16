// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL
// Now admitted finite construct: create_branch. Native execution completes without an assertion violation.
#include <pthread.h>
#include "../concurrency_native.h"
int x = 0;
void *worker(void *a) { x = 1; return 0; }
int main(void) { pthread_t t; if(__VERIFIER_nondet_int()) { pthread_create(&t, 0, worker, 0); pthread_join(t, 0); } }
