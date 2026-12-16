// RUN: --property-file %S/properties/unreach-call.prp --unwind 4
// EXPECT: ^VERIFICATION UNKNOWN
// Helper-local addresses must not remain readable after their frame returns.
// Native nondeterminism selects the valid global-address return.
#include <pthread.h>
#include "../concurrency_native.h"
int x;
void *worker(void *a) { x=1; return 0; }
void *helper(void *a) {
 int local=1; if(__VERIFIER_nondet_int()) return a; return &local;
}
int main(void) {
 pthread_t t; pthread_create(&t,0,worker,0); pthread_join(t,0);
 int *p=helper(&x); if(*p!=1) reach_error(); return 0;
}
