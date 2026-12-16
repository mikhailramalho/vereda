// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN
// Reached excluded construct: recursion. Native execution completes without an assertion violation.
#include <pthread.h>
#include "../concurrency_native.h"
int x = 0;
int f(int n) { return n ? f(n-1)+1 : 0; }
void *worker(void *a) { x=f(__VERIFIER_nondet_int()); return 0; }
int main(void) { pthread_t t; pthread_create(&t, 0, worker, 0); pthread_join(t, 0); }
