// RUN: --property-file %S/properties/unreach-call.prp --unwind 4
// EXPECT: ^VERIFICATION UNKNOWN
// Numeric values cannot guess the verifier's opaque occurrence identities.
#include <pthread.h>
#include "../concurrency_native.h"
int x;
void *worker(void *a) { x=1; return 0; }
int main(void) {
 pthread_t t; pthread_create(&t,0,worker,0); pthread_t alias=t;
#ifndef VEREDA_NATIVE
 if(__VERIFIER_nondet_int()) alias=1;
#endif
 pthread_join(alias,0); if(x!=1) reach_error(); return 0;
}
