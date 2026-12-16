// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Conditional nested branches create a worker; a copied handle joins it.
// Native replay completes each child before create returns, forcing this schedule.
#include <pthread.h>
#include <stdlib.h>
#include "../concurrency_native.h"
int x;
void *worker(void *a) { x=7; return 0; }
int main(void) { pthread_t t; if(__VERIFIER_nondet_int()) {
 if(__VERIFIER_nondet_int()) { pthread_create(&t,0,worker,0); pthread_t copy=t;
 pthread_join(copy,0); if(x!=7) reach_error(); }} return 0; }
