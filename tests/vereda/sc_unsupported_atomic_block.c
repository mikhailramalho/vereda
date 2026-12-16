// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Newly admitted synchronization: atomic_block. Native execution completes without an assertion violation.
#include <pthread.h>
#include "../concurrency_native.h"
int x = 0;
void *worker(void *a) { __VERIFIER_atomic_begin(); x=1; __VERIFIER_atomic_end(); return 0; }
int main(void) { pthread_t t; pthread_create(&t, 0, worker, 0); pthread_join(t, 0); }
