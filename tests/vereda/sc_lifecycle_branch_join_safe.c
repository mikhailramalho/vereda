// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Alternative joins are mutually exclusive and both wait for the child.
// Native replay completes each child before create returns, forcing this schedule.
#include <pthread.h>
#include <stdlib.h>
#include "../concurrency_native.h"
int x;
void *worker(void *a) { x=1; return 0; }
int main(void) { pthread_t t; pthread_create(&t,0,worker,0);
 if(__VERIFIER_nondet_int()) pthread_join(t,0); else pthread_join(t,0);
 if(x!=1) reach_error(); return 0; }
